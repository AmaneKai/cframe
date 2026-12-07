# API reference

This page lists every public type, function and macro in CFrames.
Names that start with `df__` (two underscores) are private.
Do not call private names. They can change without notice.

## Contents

- [Core ideas](#core-ideas)
- [Types](#types)
- [Make a dataframe](#make-a-dataframe)
- [Read a dataframe](#read-a-dataframe)
- [Change a dataframe](#change-a-dataframe)
- [Build a column by hand](#build-a-column-by-hand)
- [Read a column](#read-a-column)
- [Nulls](#nulls)
- [Print](#print)
- [Memory and ownership](#memory-and-ownership)

## Core ideas

- A **column** is a typed C array, for example `double *`.
  A hidden header sits in memory just before element 0.
  The header holds the length, the capacity, the name and the null flags.
- A **dataframe** (`df_t`) is a list of columns.
- A **null** is a missing value.
  Each column can mark any row as null.
- A **string column** is a `char **` column.
  CFrames copies each string into the column, and the column frees the copies.

Start an empty column as a `NULL` pointer.
The push macros allocate the column on the first push.

```c
double *prices = NULL;
df_push(prices, 9.99);
df_push(prices, 4.50);
/* df_len(prices) == 2, prices[1] == 4.50 */
```

## Types

### `df_t`

```c
typedef struct {
    void **cols;
    size_t ncols;
    size_t cols_cap;
} df_t;
```

`df_t` holds the columns of one dataframe.
`ncols` is the number of columns.
Read the fields if you need them. Do not change them.

### `df_col_hdr`

`df_col_hdr` is the hidden header of each column.
Use the macros in [Read a column](#read-a-column) to read it.
[Internals](internals.md#column-memory-layout) describes the fields.

## Make a dataframe

### `df_t *df_new(void)`

Makes an empty dataframe with no columns.
Returns `NULL` if memory allocation fails.

```c
df_t *df = df_new();
```

### `df_series(name, T, ...)`

Makes one named column of type `T` from a list of values.
Returns the column as `void *`, or `NULL` if memory allocation fails.

```c
void *ages  = df_series("age",  int64_t, 25, DF_NULL, 19);
void *names = df_series("name", char *,  "alice", NULL, "carol");
```

- For a `char *` series, CFrames copies each string. A `NULL` string becomes a null.
- For an `int64_t` or `double` series, the value `DF_NULL` becomes a null.
- For other types, CFrames does not detect nulls. See [Nulls](#nulls).

### `df_from(...)`

Makes a dataframe from a list of columns.
Use it with `df_series`.
The dataframe takes ownership of each column.
CFrames skips `NULL` columns.

```c
df_t *df = df_from(
    df_series("x", double, 1.0, 2.0),
    df_series("y", double, 3.0, 4.0)
);
```

Warning: give every column the same length.
CFrames does not check the lengths.

### `bool df_add(df, name, col)`

Adds a column to the end of a dataframe, with a new name.
Returns `true` on success, or `false` if memory allocation fails.

- `df_add` copies `name`. It replaces any name the column had before.
- The dataframe takes ownership of `col`. Do not free `col` after this call.
- If `col` is a typed pointer variable that holds `NULL`, CFrames adds an empty column.
  The element size comes from the pointer type.

```c
double *score = NULL;
df_push(score, 91.0);
df_push(score, 77.5);
df_add(df, "score", score);
```

Warning: `df_add` does not check for a duplicate name.
`df_col` returns the first column with a matching name.

## Read a dataframe

### `size_t df_nrows(const df_t *df)`

Returns the number of rows.
CFrames reads the length of the first column.
Returns 0 for a `NULL` dataframe or a dataframe with no columns.

### `void *df_col(const df_t *df, const char *name)`

Returns the column with the given name, or `NULL` if no column has that name.
Assign the result to a pointer of the correct type.

```c
double *score = df_col(df, "score");
```

Warning: CFrames does not store the element type.
If you use the wrong pointer type, the program reads wrong values.

### `void *df_col_at(const df_t *df, size_t idx)`

Returns the column at position `idx`, from 0.
Returns `NULL` if `idx` is out of range.

## Change a dataframe

### `df_filter(df, i, expr)`

Keeps the rows where `expr` is true. CFrames removes all other rows.
`i` is the name of the row-index variable. `expr` can use it.

```c
int64_t *age   = df_col(df, "age");
double  *score = df_col(df, "score");
df_filter(df, i, !df_is_null(age, i) && score[i] > 90.0);
```

- CFrames evaluates `expr` once per row, in row order.
- CFrames frees the strings in the removed rows of string columns.
- Column pointers stay valid after the filter. The filter does not move the columns.

### `void df_free(df_t *df)`

Frees the dataframe, all its columns and all copied strings.
`df_free(NULL)` does nothing.

## Build a column by hand

All macros in this section take the column variable itself, not its address.
They can move the column in memory, so they update the variable.

### `df_push(col, val)`

Adds `val` to the end of `col`.
If memory allocation fails, the macro does nothing and `col` does not change.

### `df_push_null(col)`

Adds a null to the end of `col`.
The stored value is all zero bytes.

### `df_push_str(col, s)`

Adds a copy of string `s` to the end of the `char **` column `col`.
The column now owns the copy and frees it later.

Warning: use `df_push_str` for strings, not `df_push`.
`df_push` does not copy the string. Then `df_print` shows the pointer as a number.

Warning: do not pass `NULL` as `s`. Use `df_push_null(col)` for a null string.
See [Known issues](internals.md#known-issues).

### `df_col_free(col)`

Frees a column that is not in a dataframe. Then it sets `col` to `NULL`.

Warning: do not call `df_col_free` on a column that a dataframe owns.
`df_free` frees that column.

## Read a column

These macros are safe to call with a `NULL` column.

| Macro | Returns | Value for a `NULL` column |
|---|---|---|
| `df_len(col)` | The number of elements. | `0` |
| `df_cap(col)` | The number of elements that fit before the next allocation. | `0` |
| `df_null_count(col)` | The number of nulls. | `0` |
| `df_col_name(col)` | The column name, or `NULL` if it has no name. | `NULL` |
| `df_is_null(col, i)` | `true` if row `i` is null. | `false` |

`df_is_null` does not check that `i` is less than `df_len(col)`.

## Nulls

A column has a null flag for each row.
CFrames makes the flags only when the first null arrives.
A column with no nulls uses no extra memory.

`DF_NULL` is a value that marks a null in a `df_series` list.
Its value is `INT64_MIN`.

| Series type | How to write a null |
|---|---|
| `char *` | `NULL` |
| `int64_t` | `DF_NULL` |
| `double` | `DF_NULL` |
| Other types | Not supported. Use `df_push_null` on a column that you build by hand. |

Warning: in an `int64_t` series, the real value `INT64_MIN` becomes a null.

Always check `df_is_null(col, i)` before you use a value.
A null row holds zero bytes, so `col[i]` reads as `0` or `NULL`.

## Print

### `void df_print(const df_t *df, size_t max_rows)`

Prints the dataframe to `stdout` as a text table.
It prints the first `max_rows` rows. Use `0` to print all rows.
The last line shows the full row count and the column count.

- String columns align to the left. Number columns align to the right.
- Nulls print as `NULL`.
- Floating-point values print with two decimal places.
- Column widths count wide characters, such as Chinese and Japanese characters, as two columns.

CFrames does not store column types, so `df_print` guesses them:

- A column with copied strings is a string column.
- A 4-byte or 8-byte column with values that look like floating-point numbers is a float column.
- Any other column is an integer column.

See [Known issues](internals.md#known-issues) for the limits of these guesses.

## Memory and ownership

| Object | Who frees it |
|---|---|
| A dataframe | You. Call `df_free`. |
| A column in a dataframe | The dataframe. `df_free` frees it. |
| A column not in a dataframe | You. Call `df_col_free`. |
| A string added with `df_push_str` or `df_series` | The column. |
| A string added with `df_push` | You. The column does not free it. |
| A name passed to `df_add` or `df_series` | You. CFrames keeps its own copy. |

CFrames is not thread-safe.
Do not change one dataframe from two threads at the same time.
