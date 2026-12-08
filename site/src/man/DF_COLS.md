# DF_COLS

## NAME

`DF_COLS` - writes a list of names

## SYNOPSIS

```c
#include "df.h"

DF_COLS(name, ...)
```

## DESCRIPTION

`DF_COLS` writes a list of names. The CSV options use it.
`df_summarize` and `df_join_on` use it too.

| Argument | Meaning |
|---|---|
| `...` | Column names. |

## RETURN VALUE

A list that ends in `NULL`.

## ERRORS

This function does not report errors.

## EXAMPLES

```c
{{#include ../../examples/files-DF_COLS.c}}
```

Output:

```text
{{#include ../../examples/files-DF_COLS.out}}
```

## SEE ALSO

[`df_read`](df_read.md), [`df_read_csv`](df_read_csv.md), [`df_read_csv_mem`](df_read_csv_mem.md), [`df_read_csv_opts`](df_read_csv_opts.md), [`DF_TYPES`](DF_TYPES.md), [`df_read_csv_mem_opts`](df_read_csv_mem_opts.md), [`df_write_csv`](df_write_csv.md), [Files: CSV](../files.md)
