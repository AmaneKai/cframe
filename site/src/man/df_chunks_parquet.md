# df_chunks_parquet

## NAME

`df_chunks_parquet` - opens a Parquet file to read it in parts

## SYNOPSIS

```c
#include "df.h"

df_chunks *df_chunks_parquet(const char *path, df_parquet_opts opts)
```

## DESCRIPTION

`df_chunks_parquet` opens a Parquet file to read it in parts.
Each part is one row group of the file.
With `where`, it skips row groups that cannot match.

| Argument | Meaning |
|---|---|
| `path` | The file name. |
| `opts` | The Parquet options. |

## RETURN VALUE

A reader. Close it with `df_chunks_close`.

## ERRORS

The file is missing or unsupported: `NULL`. Then `df_error` gives the message.

## EXAMPLES

```c
{{#include ../../examples/large-files-df_chunks_parquet.c}}
```

Output:

```text
{{#include ../../examples/large-files-df_chunks_parquet.out}}
```

## SEE ALSO

[`df_chunks_csv`](df_chunks_csv.md), [`df_chunks_next`](df_chunks_next.md), [`df_chunks_ok`](df_chunks_ok.md), [`df_chunks_skipped`](df_chunks_skipped.md), [`df_chunks_close`](df_chunks_close.md), [Large files](../large-files.md)
