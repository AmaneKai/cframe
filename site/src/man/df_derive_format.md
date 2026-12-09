# df_derive_format

## NAME

`df_derive_format` - makes a text column with a printf format

## SYNOPSIS

```c
#include "df.h"

df_derive_format(df, name, i, format, ...)
```

## DESCRIPTION

`df_derive_format` makes a text column with a printf format.
Text of any length fits.

| Argument | Meaning |
|---|---|
| `df` | The dataframe. |
| `name` | The new column. |
| `i` | A name for the row number. |
| `format` | A `printf` format, then its values. |

## RETURN VALUE

Nothing. Check `df_ok`.

## ERRORS

The name exists already, or memory runs out. Then `df_error` gives the message.

## CAVEATS

A null number reads as 0. Use `df_derive_format_where` to keep nulls.

## EXAMPLES

```c
{{#include ../../examples/columns-df_derive_format.c}}
```

Output:

```text
{{#include ../../examples/columns-df_derive_format.out}}
```

## SEE ALSO

[Columns](../columns.md)
