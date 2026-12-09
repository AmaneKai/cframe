# Memory and speed

CFrames aims for low memory use. These habits help.

## Habits that save memory

1. Load only the columns you need, with `usecols`.
1. Prefer Parquet to CSV for large files. Parquet loads faster.
1. Ask for dates with `DF_CSV_DATE` or `DF_CSV_DATETIME`. Text dates use more memory.
1. Use `df_summarize` instead of `df_clone` and `df_groupby`.
1. Call `df_shrink` after a filter that removes most rows.
1. Free each result when you finish with it.

## What a column costs

| Type | Bytes for each row |
|---|---|
| `bool`, `int8_t` | 1 |
| `int32_t`, `float` | 4 |
| `df_date` | 4 |
| `int64_t`, `double`, `df_datetime` | 8 |
| `char *` | 8, plus the text |

Equal text loaded from a file is stored once. A column with nulls adds 1 byte for each row.

## Load two columns only

The other columns use no table memory.

```c
{{#include ../examples/memory-Load-two-columns-only.c}}
```

Output:

```text
{{#include ../examples/memory-Load-two-columns-only.out}}
```

## Look at the first rows of a big file

`max_rows` stops the reader early.

```c
{{#include ../examples/memory-Look-at-the-first-rows-of-a-big-file.c}}
```

Output:

```text
{{#include ../examples/memory-Look-at-the-first-rows-of-a-big-file.out}}
```

## Threads and memory

Define `DF_THREADS` to make Parquet reading and sorting by text faster.
Each reading thread holds one column in progress, so the peak memory grows.
Call `df_set_threads(1)` when memory matters more than time.

## Files that do not fit

1. Add `where` to a reader, so that rows you do not need are not kept.
1. Use `df_chunks_csv` or `df_chunks_parquet` to work on one part at a time.
1. Use narrow types such as `DF_CSV_INT16` for small numbers.

In one test, a 414 MB file used 29 MB of memory in parts, and 926 MB whole.
Reading in parts took about twice as long.
