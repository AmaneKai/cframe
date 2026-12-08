# df_write_csv

## NAME

`df_write_csv` - writes a dataframe to a CSV file

## SYNOPSIS

```c
#include "df.h"

bool df_write_csv(const df_t *df, const char *path)
```

## DESCRIPTION

`df_write_csv` writes a dataframe to a CSV file.
It quotes a string that would read back as a number or a null.
It returns `false` on failure.

| Argument | Meaning |
|---|---|
| `df` | The dataframe. |
| `path` | The file name. |

## RETURN VALUE

`true`.

## ERRORS

The file cannot be written: `false`. Then `df_error` gives the message.

## CAVEATS

CSV does not store types. Read dates back with `types`.

## EXAMPLES

```c
{{#include ../../examples/files-df_write_csv.c}}
```

Output:

```text
{{#include ../../examples/files-df_write_csv.out}}
```

## SEE ALSO

[`df_read`](df_read.md), [`df_read_csv`](df_read_csv.md), [`df_read_csv_mem`](df_read_csv_mem.md), [`df_read_csv_opts`](df_read_csv_opts.md), [`DF_COLS`](DF_COLS.md), [`DF_TYPES`](DF_TYPES.md), [`df_read_csv_mem_opts`](df_read_csv_mem_opts.md), [Files: CSV](../files.md)
