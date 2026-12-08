# df_chunks_csv

## NAME

`df_chunks_csv` - opens a CSV file to read it in parts

## SYNOPSIS

```c
#include "df.h"

df_chunks *df_chunks_csv(const char *path, df_csv_opts opts, size_t rows)
```

## DESCRIPTION

`df_chunks_csv` opens a CSV file to read it in parts.
Use it for a file that does not fit in memory.
It first reads the file once to find the column types.
So every part has the same types.
Set `types` for every loaded column to skip that first read.
Reading is then about twice as fast.

| Argument | Meaning |
|---|---|
| `path` | The file name. |
| `opts` | The CSV options. |
| `rows` | The rows in each part, or 0 for 65536. |

## RETURN VALUE

A reader. Close it with `df_chunks_close`.

## ERRORS

The file is missing or wrong: `NULL`. Then `df_error` gives the message.

## EXAMPLES

```c
{{#include ../../examples/large-files-df_chunks_csv.c}}
```

Output:

```text
{{#include ../../examples/large-files-df_chunks_csv.out}}
```

## SEE ALSO

[`df_chunks_parquet`](df_chunks_parquet.md), [`df_chunks_next`](df_chunks_next.md), [`df_chunks_ok`](df_chunks_ok.md), [`df_chunks_skipped`](df_chunks_skipped.md), [`df_chunks_close`](df_chunks_close.md), [Large files](../large-files.md)
