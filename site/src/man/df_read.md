# df_read

## NAME

`df_read` - reads a CSV file or a Parquet file

## SYNOPSIS

```c
#include "df.h"

df_t *df_read(const char *path)
```

## DESCRIPTION

`df_read` reads a CSV file or a Parquet file.
It looks at the first bytes of the file to choose.

| Argument | Meaning |
|---|---|
| `path` | The file name. |

## RETURN VALUE

A dataframe that you free.

## ERRORS

The file is missing or damaged: `NULL`. Then `df_error` gives the message.

## EXAMPLES

```c
{{#include ../../examples/files-df_read.c}}
```

Output:

```text
{{#include ../../examples/files-df_read.out}}
```

## SEE ALSO

[`df_read_csv`](df_read_csv.md), [`df_read_csv_mem`](df_read_csv_mem.md), [`df_read_csv_opts`](df_read_csv_opts.md), [`DF_COLS`](DF_COLS.md), [`DF_TYPES`](DF_TYPES.md), [`df_read_csv_mem_opts`](df_read_csv_mem_opts.md), [`df_write_csv`](df_write_csv.md), [Files: CSV](../files.md)
