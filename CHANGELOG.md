# Changelog

## 0.0.1

The first release. The API can still change.

- Dataframes with typed columns and nulls, in one header, `df.h`.
- CSV reading and writing, with options for columns, types, delimiter and null words.
  The reader never holds the whole file text in memory.
- Parquet reading without libraries: uncompressed and Snappy files, flat columns.
- `df_read` reads a CSV or a Parquet file.
- A CSV column of only `true` and `false` reads as `bool`, and `df_write_csv` writes `bool` as `true` and `false`.
- Number, string, true/false, date and datetime columns. Equal strings share memory.
- Date and datetime types: `df_date` takes 4 bytes, and `df_datetime` keeps microseconds.
- Filter, sort, select, rename and computed columns.
- Statistics, median, group-by and joins on one or more keys.
- `df_read_csv_opts`, `df_read_csv_mem_opts`, `df_read_parquet_opts`, `df_write_csv_opts` and `df_print_with` are macros that take the options by name: `df_read_csv_opts(path, .delim = ';')`. They need at least one option. Without the `(df_csv_opts){ ... }` cast.
- `df_sum`, `df_min` and `df_max` in a group give an exact `int64_t` column for integer and date columns, and `double` for float columns. `df_sum_int`, `df_min_int` and `df_max_int` are removed.
- `df_col_sum`, `df_col_min`, `df_col_max`, `df_col_mean`, `df_col_std`, `df_col_median` and `df_col_quantile` return a `df_val`: exact for integer columns, and null when there is no value.
- Inner, left, right, outer, semi and anti joins.
- Top-N rows, appending, and window functions.
- Reading files in parts, and filtering while reading.
- Smaller CSV column types: int8, int16, int32 and float.
- Output options: decimals, digit grouping, delimiter and quoting, for files and printing.
- Optionally read a value that does not fit its type as null.
- Replace a column in place, fill nulls from another column, round, and group-wide values.
- Distinct counts, column types, and marking your own failures.
- Check many columns once with `df_require_col`. Text columns from a `printf` format.
- `df_error_of(df)` keeps the first failure message with the dataframe. `df_set_failed(NULL, msg)` is allowed.
- `DF_EXIT_ON_ERROR` stops a script on the first error, so it needs no checks.
- One thread by default. Optional threads (`DF_THREADS`) for Parquet reading and sorting by text.
- A usage guide at the top of `df.h`, and fuzz tests for the file readers.
- Built and tested with GCC, Clang and MSVC.
- Bug fixes: damaged Parquet files can no longer overflow memory, hang or use freed strings.
  Empty float and unsigned columns keep their type after `df_append`.
  `df_filter` does nothing on a failed dataframe. `df_join` rejects a repeated key.
  Rolling sums, ranks, quantiles, `df_describe` dates and `where` with NaN give correct results.
  `df_set` and `df_fill_null` evaluate their column once. `DF_STATIC` builds link cleanly.

Known limits are listed in [docs/internals.md](docs/internals.md#known-issues).
