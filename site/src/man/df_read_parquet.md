# df_read_parquet

## NAME

`df_read_parquet` - reads a Parquet file

## SYNOPSIS

```c
#include "df.h"

df_t *df_read_parquet(const char *path)
```

## DESCRIPTION

`df_read_parquet` reads a Parquet file.
It returns `NULL` on failure.

| Argument | Meaning |
|---|---|
| `path` | The file name. |

## RETURN VALUE

A dataframe that you free.

## ERRORS

The file is damaged or uses an unsupported feature: `NULL`. Then `df_error` gives the message.

## EXAMPLES

```c
{{#include ../../examples/parquet-df_read_parquet.c}}
```

Output:

```text
{{#include ../../examples/parquet-df_read_parquet.out}}
```

## SEE ALSO

[`df_read_parquet_opts`](df_read_parquet_opts.md), [`df_read_parquet_mem`](df_read_parquet_mem.md), [Files: Parquet](../parquet.md)
