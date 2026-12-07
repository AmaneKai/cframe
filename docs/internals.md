# Internals and contributor guide

This page explains how CFrames works inside.
It is for people who change the library code.
To use the library, read the [API reference](api.md).

## Contents

- [Source files and the build](#source-files-and-the-build)
- [Column memory layout](#column-memory-layout)
- [Column growth](#column-growth)
- [Null flags](#null-flags)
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

1. It grows the column by one element.
2. It allocates `valid` if the column has none. It sets the old rows to `1`.
3. It writes zero bytes to the new element.
4. It sets the new flag to `0` and adds one to `null_count`.

`df__make_series` finds nulls in a literal list with `df__is_null_lit`:

- For a `char *` series, a `NULL` pointer is a null.
- For an 8-byte type, the bytes of `(int64_t)DF_NULL` or `(double)DF_NULL` mark a null.
- For other sizes, no value is a null.

`df__make_series` reads the type name as text from the `#T` argument.
A type name with `*` makes a string series.

## String ownership

`df__col_push_str` copies the string with `df__strdup`.
Then it sets `own_ptrs` to `true`.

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

`df__col_is_float` guesses if a column holds floating-point numbers.
It reads the exponent bits of each non-null value.
A moderate exponent means "float". A very small exponent means "small integer".

Each cell uses a 128-byte buffer.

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

These issues are in the code now (commit `e6de84e`).

1. **`df_push_str(col, NULL)` reads bad memory.**
   `df__col_push_str` passes `*col` to `df__col_push_null`. It must pass `col`.
   AddressSanitizer reports a heap-buffer-overflow.
   `df_series` with a `NULL` string avoids this path, so it works.
2. **`df_print` shows negative 32-bit integers as large positive numbers.**
   `df__fmt_cell` copies 4 bytes into an `int64_t` and does not extend the sign.
   For example, `-5` in an `int32_t` column prints as `4294967291`.
3. **The float guess can be wrong.**
   An `int64_t` column with very large values can print as a float.
   A `double` column with only very small values can print as an integer.
4. **`df_print` cuts long cells.**
   A cell longer than 127 bytes is cut short.
5. **`df_from` does not check column lengths.**
   `df_nrows` uses the first column. A shorter column causes reads past its end.
6. **`df_filter` is defined twice in `src/df_api.h`.**
   The two definitions are the same, so the compiler accepts them. Remove one.
7. **`df_push` hides allocation failure.**
   The value is lost and the caller gets no error.
8. **`DF_NULL` works only for 8-byte types.**
   An `int32_t` or `float` series cannot hold a null.
