# df_read_csv

## NAME

`df_read_csv` - reads a CSV file with a header row

## SYNOPSIS

```c
#include "df.h"

df_t *df_read_csv(const char *path)
```

## DESCRIPTION

`df_read_csv` reads a CSV file with a header row.
Each column becomes `int64_t`, `double` or `char *`, from all its values.
An empty field, `NA`, `null`, `n/a` or `nan` becomes a null.

| Argument | Meaning |
|---|---|
| `path` | The file name. |

## RETURN VALUE

A dataframe that you free.

## ERRORS

The file is missing or the text is wrong: `NULL`. Then `df_error` gives the message.

## CAVEATS

`00501` becomes the number 501. Use `types` to keep it as text.

## EXAMPLES

```c
{{#include ../../examples/files-df_read_csv.c}}
```

Output:

```text
{{#include ../../examples/files-df_read_csv.out}}
```

## SEE ALSO

[`df_read`](df_read.md), [`df_read_csv_mem`](df_read_csv_mem.md), [`df_read_csv_opts`](df_read_csv_opts.md), [`DF_COLS`](DF_COLS.md), [`DF_TYPES`](DF_TYPES.md), [`df_read_csv_mem_opts`](df_read_csv_mem_opts.md), [`df_write_csv`](df_write_csv.md), [Files: CSV](../files.md)
