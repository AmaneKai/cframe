# Files: Parquet

These functions read Parquet files. CFrames cannot write Parquet.

| Name | What it does |
|---|---|
| [`df_read_parquet`](man/df_read_parquet.md) | reads a Parquet file |
| [`df_read_parquet_opts`](man/df_read_parquet_opts.md) | reads some columns or some rows |
| [`df_read_parquet_mem`](man/df_read_parquet_mem.md) | reads Parquet bytes that are already in memory |

## What CFrames can read

- Flat tables. Lists, maps and structs are not supported.
- Files without compression, and Snappy files.

> **Warning:** polars writes Zstd files by default. Write `compression="snappy"` in polars.

A Parquet column keeps its own width. Read an `int32` column as `int32_t`.

| Parquet type | Column type |
|---|---|
| boolean | `bool` |
| int8 to int64 | `int8_t` to `int64_t` |
| uint8 to uint64 | `uint8_t` to `uint64_t` |
| float, double | `float`, `double` |
| string | `char *` |
| date | `df_date` |
| timestamp in ms, us or ns, and INT96 | `df_datetime`, in microseconds |
| decimal | `double` |
