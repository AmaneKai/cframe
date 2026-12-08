# Changelog

## 0.0.1

The first release. The API can still change.

- Dataframes with typed columns and nulls, in one header, `df.h`.
- CSV reading and writing, with options for columns, types, delimiter and null words.
  The reader never holds the whole file text in memory.
- Parquet reading without libraries: uncompressed and Snappy files, flat columns.
- `df_read` reads a CSV or a Parquet file.
- Number, string, true/false, date and datetime columns. Equal strings share memory.
- Filter, sort, select, rename and computed columns.
- Statistics, median, group-by and joins on one or more keys.
- Inner, left, right, outer, semi and anti joins.
- Top-N rows, appending, and window functions.
- Reading files in parts, and filtering while reading.
- Smaller CSV column types: int8, int16, int32 and float.
- One thread by default. Optional threads (`DF_THREADS`) for Parquet reading and sorting by text.
- A usage guide at the top of `df.h`, and fuzz tests for the file readers.
- Built and tested with GCC, Clang and MSVC.

Known limits are listed in [docs/internals.md](docs/internals.md#known-issues).
