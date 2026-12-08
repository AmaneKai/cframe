# df_read_csv_mem

## NAME

`df_read_csv_mem` - reads CSV text that is already in memory

## SYNOPSIS

```c
#include "df.h"

df_t *df_read_csv_mem(const char *buf, size_t len)
```

## DESCRIPTION

`df_read_csv_mem` reads CSV text that is already in memory.
Use it for input from a pipe or a network.

| Argument | Meaning |
|---|---|
| `buf` | The CSV text. |
| `len` | Its length in bytes. |

## RETURN VALUE

A dataframe that you free.

## ERRORS

The text is empty or wrong: `NULL`. Then `df_error` gives the message.

## EXAMPLES

```c
{{#include ../../examples/files-df_read_csv_mem.c}}
```

Output:

```text
{{#include ../../examples/files-df_read_csv_mem.out}}
```

## SEE ALSO

[`df_read`](df_read.md), [`df_read_csv`](df_read_csv.md), [`df_read_csv_opts`](df_read_csv_opts.md), [`DF_COLS`](DF_COLS.md), [`DF_TYPES`](DF_TYPES.md), [`df_read_csv_mem_opts`](df_read_csv_mem_opts.md), [`df_write_csv`](df_write_csv.md), [Files: CSV](../files.md)
