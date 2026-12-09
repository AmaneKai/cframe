# df_read_csv_opts

## NAME

`df_read_csv_opts` - reads a CSV file with options

## SYNOPSIS

```c
#include "df.h"

df_read_csv_opts(path, ...)
```

## DESCRIPTION

`df_read_csv_opts` reads a CSV file with options.
Every option has a default, so set only the ones you need.
Loading fewer columns saves memory.

| Argument | Meaning |
|---|---|
| `path` | The file name. |
| `...` | Options to set, such as `.delim = ';'`. At least one. |

## RETURN VALUE

A dataframe that you free.

## ERRORS

A name in the options is unknown, or a value does not fit: `NULL`. Then `df_error` gives the message.

## EXAMPLES

```c
{{#include ../../examples/files-df_read_csv_opts.c}}
```

Output:

```text
{{#include ../../examples/files-df_read_csv_opts.out}}
```

## SEE ALSO

[`df_read`](df_read.md), [`df_read_csv`](df_read_csv.md), [`df_read_csv_mem`](df_read_csv_mem.md), [`DF_COLS`](DF_COLS.md), [`DF_TYPES`](DF_TYPES.md), [`df_read_csv_mem_opts`](df_read_csv_mem_opts.md), [`df_write_csv`](df_write_csv.md), [Files: CSV](../files.md)
