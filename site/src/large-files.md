# Large files

These functions read a file in parts.
The whole file never has to be in memory.

| Name | What it does |
|---|---|
| [`df_chunks_csv`](man/df_chunks_csv.md) | opens a CSV file to read it in parts |
| [`df_chunks_parquet`](man/df_chunks_parquet.md) | opens a Parquet file to read it in parts |
| [`df_chunks_next`](man/df_chunks_next.md) | returns the next part of a file |
| [`df_chunks_ok`](man/df_chunks_ok.md) | tells whether reading in parts worked |
| [`df_chunks_skipped`](man/df_chunks_skipped.md) | returns how many row groups were not read |
| [`df_chunks_close`](man/df_chunks_close.md) | closes a reader and frees it |
