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
- [The failed flag](#the-failed-flag)
- [Shrinking](#shrinking)
- [Type flags](#type-flags)
- [How df_push works](#how-df_push-works)
- [String ownership](#string-ownership)
- [Row filters](#row-filters)
- [The printer](#the-printer)
- [How to add a source file](#how-to-add-a-source-file)
- [File input](#file-input)
- [Code conventions](#code-conventions)
- [Known issues](#known-issues)

## Source files and the build

The code lives in `src/`.
The script `tools/amalgamate.py` joins the files into one header, `df.h`.
This process is called amalgamation.

The script builds `df.h` in this order:

1. It adds `src/df_api.h`. This part is always visible.
2. It closes the `DF_H` guard, then adds a `#ifdef DF_IMPLEMENTATION` guard.
   A second guard stops the code from being added twice.
3. It defines `DF__PRIV` as `static`.
4. It adds each file in `IMPL_FILES`, in order.
5. It closes the guard.

The script removes each `#include "df_..."` line.
It also removes the blank lines before that line and all whitespace after it.
It keeps the standard includes, such as `<stdlib.h>`.

The script reads every source file before it writes `df.h`.
If a file is missing, it stops with an error, and `df.h` does not change.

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
| `in_frame` | `true` if a dataframe owns the column. A push or `df_col_free` is then refused. |
| `type` | The element type, a `df_type` value. `df_col` and the push macros check it. |
| `time_kind` | 0 for a number, 1 for a date (`df_date`, days in 4 bytes), 2 for a datetime (`df_datetime`, microseconds in 8 bytes). |
| `pending` | Used by `df_set`: the old string, kept until the new value is stored. |
| `data` | A flexible array member. The elements start here. |

`data` uses `alignas(max_align_t)`.
This alignment makes every element type safe to store.

## Column growth

`df__col_grow(col, needed, elem_size)` makes room for `needed` elements.

1. If `cap` is already `needed` or more, it returns at once.
2. Otherwise it calls `df__grow_cap`. The helper doubles `cap` until it reaches `needed`.
   The first capacity is 16.
3. If doubling would overflow `size_t`, the helper uses `needed`.
4. It checks the byte count for overflow. On overflow it returns `NULL`.
5. It grows the `valid` array first, then it calls `DF_REALLOC` on the block.
6. It sets the new null flags to `1`, which means "not null".

The column list of a dataframe grows the same way. Its first capacity is 8.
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

`DF_NULL` is `00000000`: a zero written with 8 digits.
As a value, it is a plain `0`, so it fits every element type.
CFrames finds nulls by text, not by value.

`DF__STR(...)` turns its arguments into a string literal in two steps:

```c
#define DF__STR_I(...) #__VA_ARGS__
#define DF__STR(...)   DF__STR_I(__VA_ARGS__)
```

The `#` operator alone does not expand macros.
The extra step expands every macro first, and then `#` turns the result into text.
So `DF_NULL`, an alias of it, and `(DF_NULL)` all give the text `00000000`.
A normal `0` gives the text `0`.

Expansion first also makes wrapper macros safe.
A wrapper expands `DF_NULL` to `00000000` before it passes the values on.
`00000000` is not a macro, so it stays the same until `DF__STR` turns it into text.

`df_series(name, T, ...)` passes two forms of the same list to `df__make_series`:

- `(const T[]){ __VA_ARGS__ }`: the values.
- `DF__STR(__VA_ARGS__)`: the text, for example `"25, 00000000, 19"`.

`df__make_series` reads the text one item at a time, beside the values:

1. `df__text_count` counts the items. If the count is not the same as the value count, the function returns `NULL`.
   This check is a safety net. The expanded text always has the same items as the array.
2. `df__text_item_end` finds the comma at the end of each item.
   It skips commas inside quotes and inside `(...)`, `{...}` and `[...]`.
   It also skips escaped quotes, such as `\"`.
3. `df__text_is_null` removes outer `(...)` and `{...}` pairs, then checks for `00000000`.
4. If the item is `00000000`, the function adds a null. Otherwise it copies the value.

`df_push(a, val)` passes `DF__STR(val)` to `df__col_commit`, which uses the same check.

`df_add_series` calls `df_series` directly. The two-step expansion keeps the text correct.

Clang treats `00000000` as a literal zero.
So `DF_NULL` in a pointer series and `{DF_NULL}` in a struct series cause no warnings.

`df__text_hides_null` looks for `00000000` as a part of a larger value, such as a ternary.
`df_push`, `df_series` and `df_set` refuse such a value. Values with braces are not checked.

## The failed flag

`df_t` has a `bool failed` field. `df_ok(df)` returns `df && !df->failed`.

`df__fail(df)` sets the flag. These functions call it on failure:

- `df__add_col` (used by `df_add`), `df__add_series` and the `df_filter` and `df_derive` macros.
- `df__select`, `df__drop`, `df_rename`, `df_sort`, `df__sort_by`, `df__drop_nulls` and `df__groupby`.

The flag never clears. One check at the end covers every earlier step.

## Shrinking

`df_shrink` calls `DF_REALLOC` on each column that has spare capacity.
The new capacity is the length, or 1 for an empty column.

It shrinks the column block first, and the null flags second.
The flags must always cover the capacity, because a push writes `valid[len]` without a check.
If the column shrink fails, the flags keep their old, larger size, which is safe.

The column blocks move, so `df_shrink` writes the new pointers into `df->cols`.
Pointers that the user holds become invalid. `df_filter` never shrinks, so its pointers stay valid.

## Type flags

CFrames stores the element type in `type`. The macro `df__type(x)` finds it with `_Generic`.
Every type that `df_type` does not name is `DF_T_OTHER`, so the checks also compare `elem_size`.
The header also holds three flags: `own_ptrs`, `is_flt` and `is_uns`.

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

Each string element is the `text` field of a `df__str`, which holds a reference count.
`df__str_new`, `df__str_retain` and `df__str_release` manage it. Never `DF_FREE` an element.
A string never changes after it is made, so any number of rows and tables can share it.
The CSV reader and the `df_str_` functions find repeats with a temporary `df__pool` for each column.
The pool turns itself off when most strings are different.
Column names are not counted: they use `df__strdup` and `DF_FREE`.

## Row filters

The `df_filter` macro has two parts.

1. The macro runs `expr` for each row. It collects the kept row numbers in a temporary `size_t` column.
2. The macro calls `df__keep_rows` with the list.

`df__keep_rows` works in place, one column at a time:

- It moves each kept row down to its new position.
- It moves the null flag with the row.
- It frees the strings in removed rows.
- It lowers `null_count` for each removed null.

The macro skips all of this when `df` has already failed.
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

## File input

`src/df_files.c` holds `df__src`, the input of every reader.
It is a memory buffer or a file. A file is read in 64 KiB chunks with `df__src_fill`,
or a range at a time with `df__src_read_at`. `df_read` looks at the first four bytes.

### The CSV reader

1. `df__csv_count_lines` counts the line breaks. The count is an upper bound on the rows,
   so every column gets its full size at once and never moves.
2. `df__csv_rows` reads every row once. A column's type follows its values:
   the first value starts the column, an integer column that meets a decimal becomes `double`
   in place, and a column that meets text is marked `redo`.
3. The `redo` columns are read again, alone, as text.
   An integer `-0` followed by a decimal also forces a second read, so the sign is kept.

`df__csv_number` reads the usual field of a number column, `[-]digits[.digits]`, in one scan from the
chunk to the column. Anything else (quotes, spaces, blanks, exponents, a field that crosses a chunk
edge, custom null words) goes through `df__csv_next` and the general code.
`df__csv_next` copies a field in one step, not one byte at a time. With `keep` false it only skips the field.
`df__fast_f64` parses most decimals without `strtod`: a value with at most 19 digits below 2^53
and a power of ten up to 22 is exact after one multiply or divide.
The writer uses a 64 KiB buffer and the same idea in reverse.

### The Parquet reader

`src/df_parquet.c` decodes the footer with a small Thrift compact-protocol reader.
Each length in the footer is checked against the bytes that are left, so a damaged file
cannot ask for a huge allocation. The reader then loads one column chunk at a time,
decompresses each page (`df__snappy`), decodes the null levels and values,
and stores them in a column that already has room for every row.
Dictionary strings are made once and shared by every row that uses them.

## Reading in parts

`src/df_stream.c` holds `df_chunks`. For CSV it reads the file once to fix the column types,
then fills one part at a time with the same row reader. For Parquet a part is a row group.
`df__pq_bounds` turns the recorded min and max of a column chunk into numbers; a group is
skipped only if those bounds prove that no row can pass. The `where` option of the whole-file
readers collects the filtered parts with `df_append`.

## How to add a source file

Use this procedure to add a new part of the library, for example CSV input.

1. Make the file in `src/`, for example `src/df_csv.c`.
2. Add `#include "df_api.h"` and `#include "df_internal.h"` at the top.
3. Mark public functions with `DF_API`. Mark private helpers with `static` or `DF__PRIV`.
4. Add the declarations of public functions to `src/df_api.h`.
5. Add the file name to `IMPL_FILES` in `tools/amalgamate.py`.
6. Add tests to `tests/test_main.c`.
7. Run `make test`.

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

These are the limits of version 0.0.1.

### Speed and memory

- CFrames uses one thread unless `DF_THREADS` is defined. Even then, only Parquet reading and sorting
  by text use threads. CSV reading, grouping and joins use one thread.
- Reading a CSV file takes about twice as long as reading the same data from Parquet on one thread.
- `df_chunks_csv`, and a CSV read with `where`, read the file twice unless every loaded column has a type.
- A CSV integer column uses 8 bytes for each value, unless you ask for a narrower type.
- Each row of a string column holds an 8-byte pointer. There is no category type with small codes.
- `df_shrink` and `df__keep_rows` do not shrink memory by themselves: a filter keeps the old capacity.
  Shrinking moves the columns, and `df_filter` promises that column pointers stay valid.

### Missing features

- Cross joins.
- Pivot and melt.
- Writing Parquet. The CSV writer writes commas only.
- Zstd, Gzip, LZ4 and Brotli compression in Parquet, and nested Parquet columns.
- Parquet page checksums are not checked. A damaged value in a page can load without an error.
- `df_print` does not shorten wide tables or long values.

### Behaviour to know

- The text `00000000` always means `DF_NULL`. A real zero written with eight digits becomes a null.
- A null reads as `0` or `NULL`. `df_filter` and `df_derive` do not skip nulls for you.
- The text of a string column is read-only. Change a row with `df_set`.
- `df_ok` does not say which operation failed, and the flag never clears.
  `df_error` holds the message of the latest failure.
- Dates have no time zone. Times with a zone are converted to UTC.
- String functions change the case of ASCII letters only.

### Platforms

- CI builds and tests with GCC and Clang on Linux, Clang on macOS, and MSVC on Windows.
- MSVC needs `/std:c11 /Zc:preprocessor`.
- The implementation needs a C11 compiler. C++ is not supported.
