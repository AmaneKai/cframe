# df_write_csv_opts

## NAME

`df_write_csv_opts` - writes a CSV file in a chosen form

## SYNOPSIS

```c
#include "df.h"

bool df_write_csv_opts(const df_t *df, const char *path, df_write_opts opts)
```

## DESCRIPTION

`df_write_csv_opts` writes a CSV file in a chosen form.
`float_decimals` sets the decimal places.
`thousands_sep` groups the digits of float columns, so years stay whole.
`group_cols` names the columns to group instead.
`delim` sets the separator.
`quote` is `DF_QUOTE_TYPED`, `DF_QUOTE_NEEDED` or `DF_QUOTE_ALL`.

| Argument | Meaning |
|---|---|
| `df` | The dataframe. |
| `path` | The file name. |
| `opts` | The options. |

## RETURN VALUE

`true`.

## ERRORS

The file cannot be written: `false`. Then `df_error` gives the message.

## CAVEATS

Decimals and separators change what the file reads back as.

## EXAMPLES

```c
{{#include ../../examples/files-df_write_csv_opts.c}}
```

Output:

```text
{{#include ../../examples/files-df_write_csv_opts.out}}
```

## SEE ALSO

[Files: CSV](../files.md)
