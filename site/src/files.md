# Files: CSV

These functions read and write CSV files. Each reader returns a new dataframe that you free.
A reader returns `NULL` on failure, and `df_error` says why.

| Name | What it does |
|---|---|
| [`df_read`](man/df_read.md) | reads a CSV file or a Parquet file |
| [`df_read_csv`](man/df_read_csv.md) | reads a CSV file with a header row |
| [`df_read_csv_mem`](man/df_read_csv_mem.md) | reads CSV text that is already in memory |
| [`df_read_csv_opts`](man/df_read_csv_opts.md) | reads a CSV file with options |
| [`DF_COLS`](man/DF_COLS.md) | writes a list of names |
| [`DF_TYPES`](man/DF_TYPES.md) | sets the type of some columns |
| [`df_read_csv_mem_opts`](man/df_read_csv_mem_opts.md) | reads CSV text in memory, with options |
| [`df_write_csv`](man/df_write_csv.md) | writes a dataframe to a CSV file |
| [`df_write_csv_opts`](man/df_write_csv_opts.md) | writes a CSV file in a chosen form |

## Options

| Field | Meaning |
|---|---|
| `delim` | The field separator. The default is a comma. |
| `skip_rows` | Lines to skip before the header. |
| `max_rows` | The most data rows to read. 0 reads all rows. |
| `usecols` | Load only these columns. Write them with `DF_COLS`. |
| `types` | Set column types. Write them with `DF_TYPES`. |
| `na_values` | Words that mean null. They replace the default words. |
| `skip_space` | Ignore spaces before each field. |
| `infer_quoted` | Find number types in quoted fields too. |
| `where` | Keep only rows that pass. Write it with `DF_WHERE`. |
| `bad_as_null` | A value that does not fit its given type becomes a null. |
| `drop_fraction` | Accept more than 6 decimals of a second, and drop the extra. |

| Type | Column type | Accepts |
|---|---|---|
| `DF_CSV_INT` | `int64_t` | Whole numbers. |
| `DF_CSV_FLOAT` | `double` | Numbers. |
| `DF_CSV_STRING` | `char *` | Any text. |
| `DF_CSV_BOOL` | `bool` | `true`, `false`, `1`, `0`. |
| `DF_CSV_DATE` | `df_date` | `2026-01-05` |
| `DF_CSV_DATETIME` | `df_datetime` | `2026-01-05 10:30:00.25` |
| `DF_CSV_INT8`, `DF_CSV_INT16`, `DF_CSV_INT32` | `int8_t`, `int16_t`, `int32_t` | Whole numbers that fit. |
| `DF_CSV_FLOAT32` | `float` | Numbers, with less precision. |
| `DF_CSV_AUTO` | Found from the values. | Anything. |

**Change:** `DF_CSV_DATE` once gave an `int64_t` column of Unix seconds.
It now gives a `df_date` column of days.
Old code that asks for `int64_t` still compiles, but `df_col` returns `NULL` at run time.
Use `df_col(df, "day", df_date)`.
