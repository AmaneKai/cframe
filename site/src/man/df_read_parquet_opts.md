# df_read_parquet_opts

## NAME

`df_read_parquet_opts` - reads some columns or some rows

## SYNOPSIS

```c
#include "df.h"

df_t *df_read_parquet_opts(const char *path, df_parquet_opts opts)
```

## DESCRIPTION

`df_read_parquet_opts` reads some columns or some rows.
The reader does not touch the other columns.
`usecols` lists the columns. `max_rows` limits the rows.
`max_rows` counts rows before `where`, also in row groups that `where` skips.

| Argument | Meaning |
|---|---|
| `path` | The file name. |
| `opts` | `usecols` and `max_rows`. |

## RETURN VALUE

A dataframe that you free.

## ERRORS

A name in `usecols` is unknown: `NULL`. Then `df_error` gives the message.

## EXAMPLES

```c
{{#include ../../examples/parquet-df_read_parquet_opts.c}}
```

Output:

```text
{{#include ../../examples/parquet-df_read_parquet_opts.out}}
```

## SEE ALSO

[`df_read_parquet`](df_read_parquet.md), [`df_read_parquet_mem`](df_read_parquet_mem.md), [Files: Parquet](../parquet.md)
