# DF_TYPES

## NAME

`DF_TYPES` - sets the type of some columns

## SYNOPSIS

```c
#include "df.h"

DF_TYPES({name, type}, ...)
```

## DESCRIPTION

`DF_TYPES` sets the type of some columns.
A value that does not fit makes the read fail.

| Argument | Meaning |
|---|---|
| `...` | Pairs of a name and a type. |

## RETURN VALUE

A list for the `types` option.

## ERRORS

This function does not report errors.

## EXAMPLES

```c
{{#include ../../examples/files-DF_TYPES.c}}
```

Output:

```text
{{#include ../../examples/files-DF_TYPES.out}}
```

## SEE ALSO

[`df_read`](df_read.md), [`df_read_csv`](df_read_csv.md), [`df_read_csv_mem`](df_read_csv_mem.md), [`df_read_csv_opts`](df_read_csv_opts.md), [`DF_COLS`](DF_COLS.md), [`df_read_csv_mem_opts`](df_read_csv_mem_opts.md), [`df_write_csv`](df_write_csv.md), [Files: CSV](../files.md)
