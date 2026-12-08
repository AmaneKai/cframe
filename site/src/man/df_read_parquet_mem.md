# df_read_parquet_mem

## NAME

`df_read_parquet_mem` - reads Parquet bytes that are already in memory

## SYNOPSIS

```c
#include "df.h"

df_t *df_read_parquet_mem(const void *buf, size_t len, df_parquet_opts opts)
```

## DESCRIPTION

`df_read_parquet_mem` reads Parquet bytes that are already in memory.

| Argument | Meaning |
|---|---|
| `buf` | The file bytes. |
| `len` | Their number. |
| `opts` | `usecols` and `max_rows`. |

## RETURN VALUE

A dataframe that you free.

## ERRORS

The bytes are not a Parquet file: `NULL`. Then `df_error` gives the message.

## EXAMPLES

```c
{{#include ../../examples/parquet-df_read_parquet_mem.c}}
```

Output:

```text
{{#include ../../examples/parquet-df_read_parquet_mem.out}}
```

## SEE ALSO

[`df_read_parquet`](df_read_parquet.md), [`df_read_parquet_opts`](df_read_parquet_opts.md), [Files: Parquet](../parquet.md)
