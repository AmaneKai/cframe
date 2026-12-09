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
- [Errors](#errors)
- [CSV](#csv)
- [Parquet](#parquet)
- [Select, sort and reshape](#select-sort-and-reshape)
- [Statistics, group-by and joins](#statistics-group-by-and-joins)
- [Memory and ownership](#memory-and-ownership)

## Core ideas

- A **column** is a typed C array, for example `double *`.
  A hidden header sits in memory just before element 0.
  The header holds the length, the capacity, the name and the null flags.
- A **dataframe** (`df_t`) is a list of columns.
- A **null** is a missing value.
  Each column can mark any row as null.
- A **string column** is a `char **` or `const char **` column.
  CFrames copies each string into the column, and the column frees the copies.
- Rows with equal text can share one copy. This saves memory after a CSV read, a join,
  a group, `df_clone`, `df_fill_null` and the `df_str_` functions.
  Strings that you add with `df_push`, `df_series` or `df_set` get their own copy.

A pointer such as `char *s = name[0]` is valid only until that row changes or is removed.

Warning: treat the text of a string column as read-only.
Do not write into `name[0]`, do not `free` it, and do not move a pointer from one row to another.
Use `df_set(name, i, "new text")` to change a row.

Start an empty column as a `NULL` pointer.
The push macros allocate the column on the first push.

```c
double *prices = NULL;
df_push(prices, 9.99);
df_push(prices, 4.50);
/* df_len(prices) == 2, prices[1] == 4.50 */
```

## Types

### Version

`DF_VERSION` is the version as a string, such as `"0.0.1"`.
`DF_VERSION_MAJOR`, `DF_VERSION_MINOR` and `DF_VERSION_PATCH` are numbers.

### `df_t`

```c
typedef struct {
    void **cols;
    size_t ncols;
    size_t cols_cap;
    bool   failed;
} df_t;
```

`df_t` holds the columns of one dataframe.
`ncols` is the number of columns.
`failed` is `true` after an operation on the dataframe fails. Read it with `df_ok`.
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
Returns the column as `T *`.
Returns `NULL` if memory allocation fails.

```c
int64_t *ages  = df_series("age",  int64_t, 25, DF_NULL, 19);
char   **names = df_series("name", char *,  "alice", DF_NULL, "carol");
```

- Write `DF_NULL` for a missing value. It works for every type.
- For a `char *` series, CFrames copies each string. A `NULL` string also becomes a null.
- A series can have any number of values.

CFrames records the type `T`. `df_col` checks it, and `df_print` uses it to format the column.

### `df_from(...)`

Makes a dataframe from a list of columns.
Use it with `df_series`.
The dataframe takes ownership of each column.

```c
df_t *df = df_from(
    df_series("x", double, 1.0, 2.0),
    df_series("y", double, 3.0, 4.0)
);
```

`df_from` returns `NULL` in these cases:

- A column is `NULL`, for example because `df_series` could not allocate memory.
- The columns do not all have the same length.
- A column appears twice, or a dataframe already owns it.
- A column has no name. A column that you build with `df_push` has no name:
  add it with `df_add` instead.
- Memory allocation fails.

When `df_from` returns `NULL`, it frees the columns that you gave it.
It does not free a column that another dataframe owns.

### `bool df_add(df, name, col)`

Adds a column to the end of a dataframe, with a new name.
Returns `true` on success.
Returns `false` if memory allocation fails.
It also returns `false` if the column length is not the same as `df_nrows(df)`.
It returns `false` if a dataframe already owns the column,
or if the pointer type does not match the column type.

- `df_add` copies `name`. It replaces any name the column had before.
- On success, the dataframe takes ownership of `col`. Do not free or push to `col` after this call.
- `col` must be `NULL` or a column that CFrames made. Do not pass a normal C array.
  CFrames cannot detect this mistake, and the program can crash or corrupt memory.
- On failure, `df_add` does not change who owns `col`.
  If no dataframe owns it, you still do. Free it with `df_col_free`.
  If a dataframe already owns it, do not free it.
- `col` can be a `void *` that holds a column. `df_add` then uses the type that the column stores.
  A `NULL` `void *` has no type, so `df_add` returns `false`.
- If `col` is a typed pointer variable that holds `NULL`, CFrames adds an empty column.
  The element size comes from the pointer type.

```c
double *score = NULL;
df_push(score, 91.0);
df_push(score, 77.5);
df_add(df, "score", score);
```

`df_add` refuses a name that another column already has. Only an empty name can repeat.

### `bool df_add_series(df, name, T, ...)`

Makes a series and adds it to `df` in one step.
The arguments after `df` are the same as for `df_series`.
Returns `true` on success.

```c
df_add_series(df, "region", char *, "Kanto", "Kansai", NULL, "Kyushu");
```

`df_add_series` returns `false` in these cases:

- `df_series` cannot allocate memory.
- The series length is not the same as `df_nrows(df)`.
- `df_add` cannot allocate memory.

On failure, `df_add_series` frees the new column. The dataframe does not change.

## Read a dataframe

### `size_t df_nrows(const df_t *df)`

Returns the number of rows.
CFrames reads the length of the first column.
Returns 0 for a `NULL` dataframe or a dataframe with no columns.

### `df_col(df, name, T)`

Returns the column with the given name as `T *`.
`T` is the element type.

Returns `NULL` in these cases:

- No column has that name.
- The column type is not `T`.

`df_error()` then says which case it was.
A CSV integer column holds `int64_t`. Read it as `int64_t`, not as `int` or `long`.

```c
double *score = df_col(df, "score", double);
if (!score) {
    /* No column "score", or it does not hold doubles. */
}
```

The type on the left is for the compiler.
The type in `df_col` is checked against the column when the program runs.

Always check the result. CFrames cannot check the type when the program compiles,
because it finds the column by name when the program runs.

The type must be the same, not only the same size.
For example, an `int64_t` column is not a `double` column.
`char *` and `const char *` count as the same type.
Some names are different types on one system and the same type on another,
for example `size_t` and `uint64_t`. Use the type that you made the column with.

Warning: CFrames cannot tell apart two types that are not numbers, `bool`, `char` or strings,
if they have the same size. Two structs of the same size are an example.

### `df_col_at(df, idx, T)`

Returns the column at position `idx`, from 0, as `T *`.
Returns `NULL` if `idx` is out of range, or if the column type is not `T`.

## Change a dataframe

### `df_filter(df, i, expr)`

Keeps the rows where `expr` is true. CFrames removes all other rows.
`i` is the name of the row-index variable. `expr` can use it.

```c
int64_t *age   = df_col(df, "age", int64_t);
double  *score = df_col(df, "score", double);
df_filter(df, i, !df_is_null(age, i) && score[i] > 90.0);
```

- CFrames evaluates `expr` once per row, in row order.
- If memory allocation fails, the filter removes no rows, and `df_ok(df)` becomes `false`.
- If `df` has already failed, the filter does nothing and never runs `expr`.
  This keeps a `NULL` column from `df_require_col` safe.
- CFrames evaluates the `df` argument once.
- CFrames frees the strings in the removed rows of string columns.
- Column pointers stay valid after the filter. The filter does not move the columns.
- The filter does not free memory. Call `df_shrink` to free it.

### `bool df_ok(const df_t *df)`

Returns `true` if every operation on `df` worked.
Returns `false` if any operation failed, or if `df` is `NULL`.

Every function that changes a dataframe in place sets the flag when it fails:
`df_add`, `df_add_series`, `df_filter`, `df_derive`, `df_derive_where`, `df_select`, `df_drop`,
`df_rename`, `df_sort`, `df_sort_by`, `df_drop_nulls` and `df_groupby`.
The flag stays set. Later successful operations do not clear it.

Check `df_ok` once, at the end of a sequence of operations:

```c
df_t *df = df_from(df_series("age", int64_t, 25, 31, 19));
df_add_series(df, "city", char *, "Tokyo", "Osaka", DF_NULL);
df_filter(df, i, i > 0);
if (!df_ok(df)) {
    /* An operation failed. Some steps did not happen. */
}
```

`df_ok(NULL)` returns `false`, so the check also catches a failed `df_from`.

### `bool df_shrink(df_t *df)`

Frees the unused memory of every column.
Each column keeps exactly its rows, and no spare capacity.
Returns `true` if every column shrank.
Returns `false` if a reallocation failed. That column keeps its old memory, and no data is lost.

Warning: `df_shrink` moves the columns in memory.
Every column pointer from `df_col` or `df_col_at` is invalid after the call.
Call `df_col` again before you use a column.

```c
df_filter(df, i, score[i] > 90.0);   /* Removes most rows. */
df_shrink(df);
score = df_col(df, "score", double); /* Get the column again. */
```

Call `df_shrink` after a filter that removes most rows of a large table.
For small tables, you do not need it.

### `void df_free(df_t *df)`

Frees the dataframe, all its columns and all copied strings.
`df_free(NULL)` does nothing.

## Build a column by hand

All macros in this section take the column variable itself, not its address.
They can move the column in memory, so they update the variable.
Each push macro returns `true` on success and `false` if memory allocation fails.
On failure, the column does not change.

You can push only to a column that no dataframe owns.
A push can move a column, and the dataframe would keep the old address.
Add all the values first, then call `df_add`.

A push is also refused if the pointer type does not match the column type.
A refused push is a programming mistake: CFrames calls `DF_ASSERT`, which stops the program.
If `DF_ASSERT` does not stop the program, for example with `NDEBUG`, the push returns `false`.

### `df_push(col, val)`

Adds `val` to the end of `col`.
`df_push` works for every element type, including strings.
The first push records the element type.
C converts `val` to the element type, so a push of `3.9` to an `int` column stores `3`.

```c
if (!df_push(prices, 9.99)) {
    /* Out of memory. prices still holds the old values. */
}
```

If `val` is the word `DF_NULL`, `df_push` adds a null.
`DF_NULL` must be the whole value. A value such as `x ? DF_NULL : 7` is refused,
because CFrames cannot see which branch ran. Use `df_push_null` in one branch instead.

```c
int64_t *age = NULL;
df_push(age, 25);
df_push(age, DF_NULL);   /* Row 1 is a null. */
df_push(age, 0);         /* Row 2 is a real 0. */
```

In a string column, `df_push` has two extra rules:

- It copies the string. The column owns the copy and frees it later.
- If `val` is `NULL`, it adds a null.

```c
char **region = NULL;
df_push(region, "Kanto");   /* The column stores a copy of "Kanto". */
df_push(region, NULL);      /* Row 1 is a null. */
```

Warning: to push a `const char *` value, declare the column as `const char **`.
A `char **` column causes a compiler warning for a `const char *` value.

### `df_push_null(col)`

Adds a null to the end of `col`.
The stored value is all zero bytes.
Use it for a null in a column of any type. For a string column, `df_push(col, NULL)` does the same.

### `df_col_free(col)`

Frees a column that is not in a dataframe. Then it sets `col` to `NULL`.

Do not call `df_col_free` on a column that a dataframe owns. `df_free` frees that column.
CFrames refuses the call: it calls `DF_ASSERT`, which stops the program.
If `DF_ASSERT` does not stop the program, the column and the pointer do not change.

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

### `DF_NULL`

Write `DF_NULL` in a `df_series` list, a `df_add_series` list or a `df_push` call.
Each one makes a null.

```c
df_t *df = df_from(
    df_series("name", char *,  "alice", "bob",   "charlie"),
    df_series("age",  int64_t, 25,      DF_NULL, 19)
);
```

`DF_NULL` is never confused with real data.
Its value is `0`, written with 8 digits: `00000000`.
CFrames does not look at the value. The macros turn their arguments into text,
and CFrames looks for the text `00000000`. A normal `0` is the text `0`.
So `0`, `INT32_MIN` and every other number stay real data.

These forms all work:

```c
#define MISSING DF_NULL
#define AGES(...) df_series("age", int64_t, __VA_ARGS__)

df_series("a", int64_t, 1, MISSING, (DF_NULL));   /* An alias and parentheses */
AGES(25, DF_NULL, 19);                            /* Your own wrapper macro */
df_push(age, MISSING);                            /* An alias in df_push */
```

In a struct series, write `{DF_NULL}` with braces:

```c
Vec3 *v = df_series("v", Vec3, {1, 2, 3}, {DF_NULL}, {4, 5, 6});
```

A bare `DF_NULL` fills only the first field of a struct. Then the later values shift.

Warning: do not write the number `00000000` (eight zeros) as real data.
CFrames reads it as `DF_NULL`. Write `0` instead.

### Other ways to make a null

| Where | How |
|---|---|
| A `char *` series or a string push | Write `NULL`. |
| A new row in a column that you build by hand | Call `df_push_null(col)`. |
| A row that already exists | Call `df_set_null(col, row)`. |

### `bool df_set_null(void *col, size_t row)`

Marks row `row` of `col` as null.
Returns `true` on success.
Returns `false` if `col` is `NULL`, `row` is past the end, or memory allocation fails.

```c
int64_t *age = df_series("age", int64_t, 25, 0, 19);
df_set_null(age, 1);   /* Row 1 is now null. */
```

- The function sets the stored value to zero bytes.
- In a string column, the function frees the string first.
- A row that is already null stays null. The function returns `true`.
- The column does not move, so `col` stays valid. You can call it on a column in a dataframe.

Always check `df_is_null(col, i)` before you use a value.
A null row holds zero bytes, so `col[i]` reads as `0` or `NULL`.

Warning: this also applies in `df_filter`.
`df_filter(df, i, age[i] < 18)` keeps the rows where `age` is null.
Write `!df_is_null(age, i) && age[i] < 18` to drop them.

### `df_set(col, row, val)`

Changes one row that exists. Returns `true` on success.
It works on a column in a dataframe.

```c
df_set(age, 1, 40);            /* The row is no longer null. */
df_set(name, 0, "bob");        /* The column stores a copy and frees the old string. */
df_set(age, 2, DF_NULL);       /* The row becomes null. */
```

- `df_set` returns `false` if the row is past the end or the pointer type is wrong.
- The macro uses `row` more than once. Do not pass an expression such as `i++`.
- Warning: do not assign with `=` to a string column or to a null row.
  `name[0] = "bob"` makes `df_free` free a string literal, and the program crashes.
  `age[1] = 40` leaves a null row null.

## Print

### `void df_print(const df_t *df, size_t max_rows)`

Prints the dataframe to `stdout` as a text table.
It prints the first `max_rows` rows. Use `0` to print all rows.
The last line shows the full row count and the column count.

- String columns align to the left. Number columns align to the right.
- Nulls print as `NULL`.
- Floating-point values print with two decimal places.
- Column widths count wide characters, such as Chinese and Japanese characters, as two columns.

`df_print` chooses the format from the column header:

- A column with copied strings prints as text.
- A column from a `float` or `double` push or series prints with two decimal places.
- A column of an unsigned type prints as an unsigned integer. Examples are `uint32_t` and `size_t`.
- Another column with 1, 2, 4 or 8-byte elements prints as a signed integer.
- A column with any other element size prints as `<Nb>`, where N is the size in bytes.

Very large floating-point values print in short exponent form.
A value of 10^15 or more, or of -10^15 or less, prints like `1e+100`.

## Errors

### `const char *df_error(void)`

Returns a message about the latest failure in this thread, or `""` if there was none.
Read it only after a function reports a failure. A later success does not clear it.
Every failure sets a message.

### `const char *df_error_of(const df_t *df)`

Returns the message of the first failure of `df`, or `""` if it has not failed.
The message stays with `df`, so later calls do not replace it.
For `NULL` it returns `df_error()`.
Use it when you check `df_ok` once, after several steps.

## CSV

### `df_t *df_read_csv(const char *path)`
### `df_t *df_read_csv_mem(const char *buf, size_t len)`

Reads comma-separated text with a header row. Returns `NULL` on failure.
`df_read_csv` reads the file one chunk at a time, so the whole file is never in memory.
It first counts the lines, then reads the values in one pass.
A column that holds numbers and then text is read a second time, alone.
The reader needs a regular file, not a pipe: use `df_read_csv_mem` for other input.

- Each column becomes `int64_t`, `double` or `char *`, from all of its values.
- An unquoted empty field, or `null`, `na`, `n/a` or `nan` in any case, is a null.
- A quoted value is always a string.
- An integer too big for `int64_t` keeps its column as strings.
- A short row gets nulls for the missing fields.
- With one column, an empty line is a null row. Otherwise CFrames skips empty lines.

The read fails for a quote that never closes, text after a closing quote,
a row with more non-empty fields than the header, a repeated header name,
a NUL byte in a field that CFrames reads, or UTF-16 input.

Warning: unquoted values are converted. `00501` becomes the number 501,
and the country code `NA` becomes a null.

### `df_read_csv_opts(path, ...)` and `df_read_csv_mem_opts(buf, len, ...)`

The `_opts` forms are macros. Name the options you need, such as `.delim = ';'`. They need at least one option; with none, call `df_read_csv` or `df_read_csv_mem`.

```c
df_t *df = df_read_csv_opts("trips.csv",
    .usecols = DF_COLS("zip", "pickup", "fare"),
    .types   = DF_TYPES({"zip", DF_CSV_STRING}, {"pickup", DF_CSV_DATETIME}));
if (!df) puts(df_error());
```

Every field is optional.

| Field | Effect |
|---|---|
| `delim` | The field separator. The default is `,`. |
| `skip_rows` | Lines to skip before the header. |
| `max_rows` | Read at most this many data rows. 0 reads all. |
| `usecols` | Load only these columns. They keep their file order. Other columns use no table memory. |
| `types` | Set the type of a column. A value that does not fit makes the read fail. |
| `na_values` | The words that mean null. They replace the default words and are case-sensitive. An empty field is always null. |
| `skip_space` | Ignore spaces before each field, as in `1, "x,y"`. |
| `infer_quoted` | Find number types in quoted fields too, for files that quote every value. |
| `drop_fraction` | Accept more than 6 decimals of a second in a date column, and drop the extra. |

`delim` cannot be a quote or a line break.
A repeated header name makes the read fail, unless `usecols` leaves that name out.
`usecols` fails if it names a column that the header has more than once.

Types: `DF_CSV_INT` (`int64_t`), `DF_CSV_FLOAT` (`double`), `DF_CSV_STRING` (`char *`),
`DF_CSV_BOOL` (`bool`; true, false, 1 or 0, in any case), `DF_CSV_DATE` and `DF_CSV_DATETIME`.

With `DF_CSV_AUTO`, a column is `bool` if every value is `true` or `false`, in any case.
Spaces around a word are ignored, as around a number. Nulls stay null.
Any other word, also `1`, `0`, `yes` or `T`, makes the whole column text, and the text is kept as written.
A `true` or `false` in a column of numbers makes it text too.
A column of `1` and `0` stays `int64_t`: ask for `DF_CSV_BOOL` to read it as `bool`.
A quoted `"true"` is text, unless `infer_quoted` is set. A type in `types` always wins.
A column of only nulls is text.

### Dates and times

A date is a `df_date`: a struct that holds `days` since 1970-01-01, in 4 bytes.
A datetime is a `df_datetime`: a struct that holds `us`, microseconds since 1970-01-01, in 8 bytes.
Neither has a time zone. Read a column with the type: `df_col(df, "day", df_date)`.
`df_col_type` gives `DF_T_DATE` or `DF_T_DATETIME`.
`df_print` and `df_write_csv` show them as dates. CFrames never guesses this type:
ask for it in `types`, also when you read a file that you wrote.

**Change:** `DF_CSV_DATE` once gave an `int64_t` column of Unix seconds. It now gives a `df_date` column of days.
Old code that asks for `int64_t` still compiles, but `df_col` returns `NULL` at run time.

The accepted forms are `YYYY-MM-DD`, then optionally `HH:MM`, `HH:MM:SS` or `HH:MM:SS.ffffff`
after a space or `T`. A time can end in `Z`, `+09:00` or `+0900`. CFrames converts it to UTC.
A date takes no time of day. More than 6 decimals are refused, unless a CSV read sets `drop_fraction`.

```c
df_date d = df_date_ymd(2026, 9, 1);
df_datetime t;
df_parse_datetime("2026-09-01 13:45:07.25", &t);

df_year(d); df_weekday(d);            /* parts of a date or a datetime */
df_hour(t); df_microsecond(t);        /* parts of a datetime */

.where = DF_WHERE(df_when_date("pickup", DF_GE, d))   /* a read option; a plain number is refused */
```

A null date is made with `df_push_null`, because `DF_NULL` does not fit in a struct.
In `df_groupby` and `df_summarize`, `df_min` and `df_max` of a date column give a date.
A sum, mean or median of a date column fails. A date key does not join to a plain integer.
`df_col_min` and `df_col_max` return the day count or the microseconds, exact, in `i`.

A column of Unix seconds is an `int64_t` column. Turn it into datetimes:

```c
int64_t *secs = df_col(df, "secs", int64_t);
df_derive(df, "when", df_datetime, i, df_datetime_from_unix(secs[i]));
```

`df_date_from_unix`, `df_date_unix` and `df_datetime_unix` convert the other ways.

### `bool df_write_csv(const df_t *df, const char *path)`

Writes the dataframe. Returns `false` on failure.
CFrames quotes a string that would read back as a number or a null,
writes floats with enough digits to keep their value, and writes a `bool` as `true` or `false`.

A round trip does not keep these:

- The exact type: every integer reads back as `int64_t` and `float` as `double`.
- A column with only nulls, which reads back as `char *`.
- A float NaN, which reads back as a null.

## Parquet

### `df_read(path)`

Reads a CSV or a Parquet file. A Parquet file starts with the bytes `PAR1`. Any other file is read as CSV.

### `df_read_parquet(path)`, `df_read_parquet_opts(path, ...)`, `df_read_parquet_mem(buf, len, opts)`

```c
df_t *df = df_read_parquet_opts("trips.parquet",
    .usecols  = DF_COLS("pickup", "fare"),
    .max_rows = 1000);
if (!df) puts(df_error());
```

| Field | Effect |
|---|---|
| `usecols` | Load only these columns. The reader does not touch the others. |
| `max_rows` | Read at most this many rows. 0 reads all. |

The reader loads one column chunk at a time, so it needs little memory beyond the table.

CFrames reads flat tables with these column types:

| Parquet type | CFrames column |
|---|---|
| boolean | `bool` |
| int8, int16, int32, int64 | `int8_t`, `int16_t`, `int32_t`, `int64_t` |
| uint8, uint16, uint32, uint64 | `uint8_t`, `uint16_t`, `uint32_t`, `uint64_t` |
| float, double | `float`, `double` |
| string, enum, JSON, plain bytes | `char *` |
| date | `df_date` column |
| timestamp in ms, us or ns, and INT96 | `df_datetime` column, in microseconds |
| decimal | `double` |

Warning: a Parquet column keeps its own type. Read an int32 column with `df_col(df, "x", int32_t)`,
not with `int64_t`. A CSV integer column is always `int64_t`.

The reader supports uncompressed and Snappy files, data pages version 1 and 2, and the
PLAIN, dictionary, RLE and DELTA_BINARY_PACKED encodings.
It does not read Zstd, Gzip, LZ4 or Brotli files, nested columns (lists, maps, structs),
times of day, UUID or float16 columns. It reports the column and the reason.
polars writes Zstd by default: use `df.write_parquet(path, compression="snappy")`.
pandas and pyarrow write Snappy by default.

CFrames cannot write Parquet.

## Select, sort and reshape

| Call | Effect |
|---|---|
| `df_select(df, "a", "b")` | Keeps these columns, in this order. |
| `df_drop(df, "a")` | Removes columns. |
| `df_rename(df, "old", "new")` | Renames a column. The new name must be free. |
| `df_head(df, n)`, `df_tail(df, n)`, `df_slice(df, offset, count)` | Keeps a range of rows. |
| `df_sort(df, "a", DF_ASC)` | Sorts by one column. The sort is stable. Nulls come last. |
| `df_drop_nulls(df, "a")`, `df_drop_any_null(df)` | Removes rows with nulls. |
| `df_fill_null(col, val)` | Replaces every null in a column. |
| `df_clone(df)` | Returns a deep copy. |
| `df_sort_by(df, df_asc("a"), df_desc("b"))` | Sorts by several columns. The first is the most important. |
| `df_str_trim(col)`, `df_str_lower(col)`, `df_str_upper(col)` | Changes a string column in place. ASCII only. |

These functions change the dataframe or column in place, except `df_clone`.
`df_fill_null` refuses `DF_NULL` as the fill value, and calls `DF_ASSERT`.
It also refuses a `NULL` string value. It returns `false` and sets `df_error`.
`df_set` and `df_fill_null` evaluate the `col` argument once.

## Computed columns

### `df_derive(df, name, T, i, expr)`
### `df_derive_where(df, name, T, i, cond, expr)`

Adds a column of type `T` with one value for each row. `i` is the row index, as in `df_filter`.
`df_derive_where` makes the row null where `cond` is false.

```c
double *fare = df_col(df, "fare", double), *tip = df_col(df, "tip", double);
df_derive_where(df, "tip_pct", double, i,
                !df_is_null(fare, i) && !df_is_null(tip, i) && fare[i] > 0,
                100 * tip[i] / fare[i]);
if (!df_ok(df)) puts(df_error());
```

Nulls do not carry over by themselves: a null reads as 0. Test for them in `cond`.
Check `df_ok` after the call. It fails if the name is taken or memory runs out.

### Date parts

`df_year`, `df_month`, `df_day` and `df_weekday` take a `df_date` or a `df_datetime`.
`df_hour`, `df_minute`, `df_second` and `df_microsecond` take a `df_datetime`.
Monday is weekday 0.

```c
df_datetime *pickup = df_col(df, "pickup", df_datetime);
df_derive(df, "weekday", int, i, df_weekday(pickup[i]));
```

## Statistics, group-by and joins

`df_col_sum`, `df_col_mean`, `df_col_min`, `df_col_max`, `df_col_std`, `df_col_median` and
`df_col_quantile` return a `df_val`: a whole number (`DF_VAL_INT`, read `i`), a decimal
(`DF_VAL_FLOAT`, read `f`) or null (`DF_VAL_NULL`).
Sum, min and max of an integer or date column are exact whole numbers.
A sum that does not fit `int64_t` is null, and `df_error` says why.
A column that is not numeric, or has no value, gives null. The sum of no values is 0.
`df_val_f64(v)` gives a `double`, with NaN for null. `df_val_i64(v)` gives an `int64_t`, with 0 for null.
`df_val_is_null(v)` tests for null.
They skip nulls and NaN.
`df_col_std` is the sample standard deviation (it divides by n - 1).
It returns null for fewer than two values.
`df_describe(df)` prints the count, null count, mean, std, min and max of every column.
Its count includes NaN values; the other statistics skip them.
`df_col_median(col)` and `df_col_quantile(col, q)` interpolate between values, as pandas does.
In a group, use `df_median("price", "med")`.

```c
df_groupby(df, "city", df_count("n"), df_sum("price", "total"), df_mean("price", "avg"));
```

`df_groupby` replaces the dataframe with one row per key, in order of first appearance.
Null keys form their own group. Each alias must differ from the key and from other aliases.

`df_summarize` does the same with one or more keys and returns a new dataframe.
The input does not change, so you do not need `df_clone`.

```c
df_t *g = df_summarize(df, DF_COLS("city", "year"),
                       df_count_col("price", "n"), df_sum("qty", "total"));
```

`df_count` counts rows. `df_count_col` counts the values that are not null.

In a group, sum, min and max of an integer or date column give an exact `int64_t` column
(a date column for min and max). A float column gives `double`.
An integer sum that does not fit in `int64_t` fails.

```c
df_t *all = df_join(users, orders, "id", DF_JOIN_LEFT);
df_t *two = df_join_on(sales, plan, DF_COLS("city", "year"), DF_JOIN_INNER);
```

`how` is `DF_JOIN_INNER`, `DF_JOIN_LEFT`, `DF_JOIN_RIGHT`, `DF_JOIN_OUTER`,
`DF_JOIN_SEMI` or `DF_JOIN_ANTI`. A right join follows the right row order.
An outer join is a left join, then the right rows that matched nothing.
In a right or outer join, a row with no left side takes its key from the right.
A semi or anti join keeps left columns only.
A key name can appear once in `keys`. A repeated key gives `NULL`.

`df_join` returns a new dataframe, or `NULL` on failure.
Integer keys of different widths match by value.
A right column with a taken name gets `_right`, then `_right2`, and so on.

## Top rows, appending and windows

```c
df_top(df, "price", 10, DF_DESC);          /* the 10 largest, in order */
df_append(df, more);                       /* same names and types */
df_window(df, "running", df_cumsum("qty"), DF_COLS("city"));
```

`df_append` matches columns by name. Columns with an empty name match in order.
A float or unsigned column keeps its type, also if `df` had no rows.

Window functions: `df_cumsum`, `df_cummin`, `df_cummax`, `df_row_number`, `df_rank`, `df_lag`,
`df_lead`, `df_rolling_sum` and `df_rolling_mean`. They use the current row order.
A null or NaN gives a null and is not counted, also in `df_rank`.
A rolling sum stays correct after an infinity or a huge value leaves the window.
`df_group_min` and `df_group_max` fail if a `uint64_t` value does not fit `int64_t`.

## Conditions and large files

```c
df_t *df = df_read_csv_opts("sales.csv",
    .where = DF_WHERE(df_when("amount", DF_GT, 100), df_when_text("city", DF_EQ, "Tokyo")));

df_chunks *it = df_chunks_csv("huge.csv", (df_csv_opts){0}, 100000);
for (df_t *part; (part = df_chunks_next(it)); df_free(part)) {
    /* work on one part */
}
if (!df_chunks_ok(it)) puts(df_error());
df_chunks_close(it);
```

A null passes no condition. All conditions must hold.
To filter a table that is already loaded, use `df_filter`.
With `where` or `df_chunks_csv`, CFrames first reads a CSV file once to find the column types.
Give every loaded column a type in `types` to skip that read.
`df_chunks_parquet` returns one row group at a time, and skips groups that cannot match.

## Output, messy input and replacing

```c
df_write_csv_opts(df, "out.csv",
    .float_decimals = 2, .thousands_sep = ',', .quote = DF_QUOTE_NEEDED);
df_print_with(df, .float_decimals = 2, .thousands_sep = ',');

df_t *in = df_read_csv_opts("in.csv",
    .types = DF_TYPES({"price", DF_CSV_FLOAT}), .bad_as_null = true);

char **raw = df_col(df, "price", char *);
df_derive_replace(df, "price", double, i, raw[i] ? strtod(raw[i], NULL) : 0);

df_window(df, "avg", df_group_mean("lat"), DF_COLS("province"));
df_fill_null_from(df, "lat", "avg");
df_round(df, 2);
```

Also: `df_replace`, `df_nunique`, `df_group_sum`, `df_group_min`, `df_group_max`,
`df_col_type` (with `DF_T_INT64` and `DF_T_UINT64`) and `df_set_failed`.
`df_set_failed(NULL, message)` is allowed: it sets `df_error` only.
For the share of rows that pass a test, take `df_mean` of a `bool` column.

`thousands_sep` groups float columns only. Name columns in `group_cols` to group exactly those.

## Stop on the first error

Define `DF_EXIT_ON_ERROR` before the include. Any failure then prints its message and ends the program.

## Checking columns once

```c
double *cost = df_require_col(df, "cost", double);
int    *year = df_require_col(df, "year", int);
df_derive_format(df, "label", i, "%d: %.2f", year[i], cost[i]);
if (!df_ok(df))
    puts(df_error());
```

`df_require_col` marks the dataframe as failed. Every `df_derive` macro then does nothing.
Your own loops still need the check. `df_col_nunique` counts the different values of a column.

## Memory and ownership

| Object | Who frees it |
|---|---|
| A dataframe | You. Call `df_free`. |
| A column in a dataframe | The dataframe. `df_free` frees it. |
| A column not in a dataframe | You. Call `df_col_free`. |
| A string added with `df_push`, `df_series` or `df_add_series` | The column. CFrames copies it. |
| The string that you passed in | You. CFrames keeps its own copy. |
| A name passed to `df_add`, `df_series` or `df_add_series` | You. CFrames keeps its own copy. |

CFrames is not thread-safe.
Do not change one dataframe from two threads at the same time.
