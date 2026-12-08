# Changelog

## 0.0.1

The first release. The API can still change.

- Dataframes with typed columns and nulls, in one header, `df.h`.
- CSV reading and writing, with options for columns, types, delimiter and null words.
  The reader makes one pass over the file and never holds the whole file in memory.
- Parquet reading without libraries: uncompressed and Snappy files, flat columns.
- `df_read` reads a CSV or a Parquet file.
- Number, string, true/false, date and datetime columns. Equal strings share memory.
- Filter, sort, select, rename and computed columns.
- Statistics, median, group-by and joins on one or more keys.

Known limits are listed in [docs/internals.md](docs/internals.md#known-issues).
