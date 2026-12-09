# df_read_csv_mem_opts

## NAME

`df_read_csv_mem_opts` - reads CSV text in memory, with options

## SYNOPSIS

```c
#include "df.h"

df_t *df_read_csv_mem_opts(buf, len, ...)
```

## DESCRIPTION

`df_read_csv_mem_opts` reads CSV text in memory, with options.
Here `infer_quoted` reads a file that puts quotes around every value.

| Argument | Meaning |
|---|---|
| `buf` | The CSV text. |
| `len` | Its length in bytes. |
| `...` | Options to set, such as `.delim = ';'`. At least one. |

## RETURN VALUE

A dataframe that you free.

## ERRORS

The same cases as `df_read_csv_opts`. Then `df_error` gives the message.

## EXAMPLES

```c
{{#include ../../examples/files-df_read_csv_mem_opts.c}}
```

Output:

```text
{{#include ../../examples/files-df_read_csv_mem_opts.out}}
```

## SEE ALSO

[`df_read`](df_read.md), [`df_read_csv`](df_read_csv.md), [`df_read_csv_mem`](df_read_csv_mem.md), [`df_read_csv_opts`](df_read_csv_opts.md), [`DF_COLS`](DF_COLS.md), [`DF_TYPES`](DF_TYPES.md), [`df_write_csv`](df_write_csv.md), [Files: CSV](../files.md)
