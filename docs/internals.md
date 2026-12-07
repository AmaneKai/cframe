# Internals and contributor guide

This page explains how CFrames works inside.
It is for people who change the library code.
To use the library, read the [API reference](api.md).

## Contents

- [Source files and the build](#source-files-and-the-build)
- [Column memory layout](#column-memory-layout)
- [Column growth](#column-growth)
- [Null flags](#null-flags)
- [How DF_NULL works](#how-df_null-works)
- [Type flags](#type-flags)
- [How df_push works](#how-df_push-works)
- [String ownership](#string-ownership)
- [Row filters](#row-filters)
- [The printer](#the-printer)
- [How to add a source file](#how-to-add-a-source-file)
- [Code conventions](#code-conventions)
- [Known issues](#known-issues)

## Source files and the build

The code lives in `src/`.
The script `tools/amalgamate.py` joins the files into one header, `df.h`.
This process is called amalgamation.

The script builds `df.h` in this order:

1. It adds `src/df_api.h`. This part is always visible.
2. It adds a `#ifdef DF_IMPLEMENTATION` guard.
3. It defines `DF__PRIV` as `static`.
4. It adds each file in `IMPL_FILES`, in list order.
5. It closes the guard.

The script removes each `#include "df_..."` line.
It keeps the standard includes, such as `<stdlib.h>`.

Warning: the files in `src/` do not compile on their own.
`df_col.c` uses `DF__PRIV`, and only the build script defines it.
Always test through `df.h`.

## Column memory layout

Each column is one memory block.
The block starts with a `df_col_hdr` header. The elements follow the header.
The user gets a pointer to the first element, not to the header.

```text
            df__hdr(col)                 col
                 |                        |
                 v                        v
memory:  [ df_col_hdr ................ ][ e0 ][ e1 ][ e2 ] ... [ e(cap-1) ]
```

The macro `df__hdr(col)` steps back from `col` to the header.
It subtracts `offsetof(df_col_hdr, data)`.

The header has these fields:

| Field | Meaning |
|---|---|
| `name` | The column name. The header owns this string. |
| `len` | The number of elements in use. |
| `cap` | The number of elements that fit in the block. |
| `elem_size` | The size of one element in bytes. |
| `valid` | The null flags: one byte per row. `NULL` if the column has no nulls yet. |
| `valid_cap` | The number of bytes in `valid`. |
| `null_count` | The number of rows with a `0` flag. |
| `own_ptrs` | `true` if the elements are strings that the column must free. |
| `is_flt` | `true` if the elements are `float` or `double`. `df_print` reads this flag. |
| `is_uns` | `true` if the elements are an unsigned integer type or `bool`. `df_print` reads this flag. |
| `data` | A flexible array member. The elements start here. |

`data` uses `alignas(max_align_t)`.
This alignment makes every element type safe to store.

## Column growth

`df__col_grow(col, needed, elem_size)` makes room for `needed` elements.

1. If `cap` is already `needed` or more, it returns at once.
2. Otherwise it doubles `cap`. The first capacity is 16.
3. If the doubled value is still too small, it uses `needed`.
4. It checks the byte count for overflow. On overflow it returns `NULL`.
5. It grows the `valid` array first, then it calls `DF_REALLOC` on the block.
6. It sets the new null flags to `1`, which means "not null".

The function returns the new `data` pointer.
The block can move, so every caller must store the result.
The push macros do this. They change the column variable only on success.

## Null flags

CFrames makes the `valid` array on the first null.
A column with no nulls has `valid == NULL`.

`df__col_push_null` does these steps:

1. If the column exists and has no `valid` array, it allocates one. It sets all flags to `1`.
2. It grows the column by one element.
3. If the column is new, it allocates `valid` now.
4. It writes zero bytes to the new element.
5. It sets the new flag to `0` and adds one to `null_count`.

Step 1 comes before step 2 for a reason.
Step 2 can move the block. If an allocation failed after the move, the caller would hold a freed pointer.
In this order, every failure leaves the caller's pointer valid.

`df_set_null(col, row)` marks a row that already exists:

1. It allocates `valid` if the column has none. This allocation does not move the column.
2. In a string column, it frees the string.
3. It writes zero bytes to the element.
4. It sets the flag to `0` and adds one to `null_count`.

If any allocation fails, `df__make_series` frees the partial column and returns `NULL`.

## How DF_NULL works

`DF_NULL` is `0`. The value is only a placeholder that fits every element type.
CFrames finds nulls by text, not by value.

The C operator `#` turns a macro argument into a string literal.
It works before any macro inside the argument is expanded.
So `#__VA_ARGS__` still holds the word `DF_NULL`, and the value array holds `0`.

`df_series(name, T, ...)` passes two forms of the same list to `df__make_series`:

- `(const T[]){ __VA_ARGS__ }`: the values.
- `#__VA_ARGS__`: the text, for example `"25, DF_NULL, 19"`.

`df__make_series` reads the text one item at a time, beside the values:

1. `df__text_count` counts the items. If the count is not the same as the value count, the function returns `NULL`.
2. `df__text_item_end` finds the comma at the end of each item.
   It skips commas inside quotes and inside `(...)`, `{...}` and `[...]`.
   It also skips escaped quotes, such as `\"`.
3. `df__text_is_null` checks if the item is `DF_NULL` or `{DF_NULL}`.
4. If it is, the function adds a null. Otherwise it copies the value.

`df_push(a, val)` passes `#val` to `df__col_commit`, which uses the same check.

The text must come from the public macro itself.
If a macro passes `__VA_ARGS__` on to another macro, the preprocessor expands the arguments first.
Then `DF_NULL` becomes `0` before the inner macro can turn it into text.
For this reason, `df_series` and `df_add_series` both call the internal `df__series` macro with their own `#__VA_ARGS__`.
`df_add_series` does not call `df_series`.

The count check in step 1 catches a macro that expands to several values.
For example, with `#define PAIR 1, 2`, the text has one item and the array has two values.
Without the check, the nulls would land on the wrong rows.

## Type flags

CFrames does not store a full type for each column.
It stores three flags in the header: `own_ptrs`, `is_flt` and `is_uns`.

The macros find the flags at compile time with `_Generic`:

- `df__is_flt(x)` is `true` for `float` and `double`.
- `df__is_uns(x)` is `true` for `bool` and the unsigned integer types.
- `df__is_str(x)` is `true` for `char *` and `const char *`.

`df_series` passes all three flags to `df__make_series`.
`df_push` and `df_push_null` set `is_flt` and `is_uns` on every push.
`df__col_commit` and `df__col_push_str` set `own_ptrs`.

## How df_push works

`df_push(a, val)` has three steps:

1. `df__col_prepare(&(a), ...)` makes room for one more element.
   It writes the new column pointer back through `&(a)`, because the block can move.
2. The macro writes `val` into the free slot after the last row. `len` does not change yet.
3. `df__col_commit(a, is_str)` counts the slot as a row.

For a string column, `df__col_commit` does more work before it counts the row:

- A `NULL` value becomes a null. The function makes the null flags if needed.
- Any other value is copied with `df__strdup`. The copy replaces the pointer in the slot.

If the copy fails, `len` does not change. The slot is outside the column, so the old pointer in it does no harm.

The macro writes the value itself, with `=`, so C converts `val` to the element type.
A function could not do this, because it does not know the element type.

`df__ensure_valid` makes the null flags for `df__col_commit`, `df_set_null` and `df__col_push_null`.
It allocates only the flags array, so it never moves the column.

## String ownership

`df__col_commit` (used by `df_push`) and `df__col_push_str` (used by `df_series`) copy each string with `df__strdup`.
Then they set `own_ptrs` to `true`.

`df__col_free` and `df__keep_rows` read `own_ptrs`.
If it is `true`, they free each string in a non-null row.
They skip null rows, because a null row holds a `NULL` pointer.

## Row filters

The `df_filter` macro has two parts.

1. The macro runs `expr` for each row. It collects the kept row numbers in a temporary `size_t` column.
2. The macro calls `df__keep_rows` with the list.

`df__keep_rows` works in place, one column at a time:

- It moves each kept row down to its new position.
- It moves the null flag with the row.
- It frees the strings in removed rows.
- It lowers `null_count` for each removed null.

The keep list must be in increasing order.
The macro always builds it in that order.
`df__keep_rows` does not shrink the memory blocks.

## The printer

`df_print` makes two passes over the rows.

1. The first pass formats each cell and finds the widest cell in each column.
2. The second pass prints the cells with padding.

The printer measures width in terminal columns, not in bytes.
`df__u8_dec` decodes one UTF-8 character.
`df__u8_cp_width` gives each character a width of 0, 1 or 2.
It uses two small tables: one for zero-width marks and one for wide characters.
The tables cover the common ranges only. They are not a full Unicode width table.

`df__cell_str` returns the text of one cell.
For a string cell, it returns the stored string directly, so long strings print in full.
For a number cell, it formats the value into a 64-byte buffer.

- It reads integers as signed or unsigned values of the element size. `is_uns` decides.
- It prints floats with `%.2f` if the size is below 10^15.
- It prints larger floats with `%.6g`. A huge value in `%.2f` needs up to 312 characters, and the buffer cuts it.
It returns the text `"NULL"` for a null row and for a row past the end of the column.

## How to add a source file

Use this procedure to add a new part of the library, for example CSV input.

1. Make the file in `src/`, for example `src/df_csv.c`.
2. Add `#include "df_api.h"` and `#include "df_internal.h"` at the top.
3. Mark public functions with `DF_API`. Mark private helpers with `static` or `DF__PRIV`.
4. Add the declarations of public functions to `src/df_api.h`.
5. Add the file name to `IMPL_FILES` in `tools/amalgamate.py`.
6. Add tests to `tests/test_main.c`.
7. Run `make test`.

The `IMPL_FILES` list already has commented-out entries for `df_csv.c`, `df_ops.c` and `df_agg.c`.

Warning: each entry in `IMPL_FILES` needs a comma after it.
Python joins two strings with no comma between them into one name.

## Code conventions

- Public names start with `df_`.
- Private names start with `df__` (two underscores).
- Macro-local variables start with `_df_`. This prefix prevents clashes with user names.
- All allocations use `DF_MALLOC`, `DF_REALLOC`, `DF_CALLOC` and `DF_FREE`.
- Functions return `NULL` or `false` when allocation fails. They do not print errors or exit.
- The code is C11. The tests use `-Wall -Wextra -Wpedantic -Wshadow`.

## Known issues

No bugs are known now.
These limits are part of the design:

1. **`df_filter` does not report an allocation failure.**
   The macro is a statement, so it cannot return a value.
   On failure, it leaves the dataframe as it was.
2. **`df__keep_rows` does not shrink memory.**
   A column keeps its capacity after a filter.
3. **`DF_NULL` works only when written directly.**
   CFrames finds it by text, so these forms store a real `0`:
   a macro alias such as `#define MISSING DF_NULL`, the form `(DF_NULL)`,
   and a user macro that passes values on to `df_series` or `df_push`.
