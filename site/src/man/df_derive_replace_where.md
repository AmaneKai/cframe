# df_derive_replace_where

## NAME

`df_derive_replace_where` - computes new values for an existing column, with nulls where a condition is false

## SYNOPSIS

```c
#include "df.h"

df_derive_replace_where(df, name, T, i, condition, expression)
```

## DESCRIPTION

`df_derive_replace_where` computes new values for an existing column, with nulls where a condition is false.
The column keeps its position.
The expression can read the old values.
Get your column pointer again afterwards.

| Argument | Meaning |
|---|---|
| `df` | The dataframe. |
| `name` | The column. |
| `T` | The new type. |
| `i` | A name for the row number. |
| `condition` | Where it is false, the value is null. |
| `expression` | The new value of one row. |

It does nothing if the dataframe has already failed.

## RETURN VALUE

Nothing. Check `df_ok`.

## ERRORS

No such column, or memory runs out. Then `df_error` gives the message.

## EXAMPLES

```c
{{#include ../../examples/columns-df_derive_replace_where.c}}
```

Output:

```text
{{#include ../../examples/columns-df_derive_replace_where.out}}
```

## SEE ALSO

[Columns](../columns.md)
