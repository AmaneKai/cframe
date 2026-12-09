# df_derive_format_where

## NAME

`df_derive_format_where` - makes a text column with a printf format, with nulls where a condition is false

## SYNOPSIS

```c
#include "df.h"

df_derive_format_where(df, name, i, condition, format, ...)
```

## DESCRIPTION

`df_derive_format_where` makes a text column with a printf format, with nulls where a condition is false.
Text of any length fits.

| Argument | Meaning |
|---|---|
| `df` | The dataframe. |
| `name` | The new column. |
| `i` | A name for the row number. |
| `condition` | Where it is false, the value is null. |
| `format` | A `printf` format, then its values. |

## RETURN VALUE

Nothing. Check `df_ok`.

## ERRORS

The name exists already, or memory runs out. Then `df_error` gives the message.

## EXAMPLES

```c
{{#include ../../examples/columns-df_derive_format_where.c}}
```

Output:

```text
{{#include ../../examples/columns-df_derive_format_where.out}}
```

## SEE ALSO

[Columns](../columns.md)
