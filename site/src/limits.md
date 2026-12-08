# Limits

Know these limits before you depend on CFrames. The version is 0.0.1, and the API can change.

## Missing features

- Right joins, outer joins, and stacking tables.
- Pivot, rolling and window functions.
- Writing Parquet.
- Zstd, Gzip, LZ4 and Brotli compression in Parquet.
- Nested Parquet columns.
- C++ support.

## Behaviour to know

- A null reads as `0` or `NULL`.
- The text of a string column is read-only. Change a row with `df_set`.
- `df_print` does not shorten wide tables.
- String functions change ASCII letters only.
- CFrames uses one thread unless you define `DF_THREADS`.
- With threads, only Parquet reading and sorting by text get faster.
