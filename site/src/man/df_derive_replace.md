# df_derive_replace

## NAME

`df_derive_replace` - computes new values for an existing column

## SYNOPSIS

```c
#include "df.h"

df_derive_replace(df, name, T, i, expression)
```

## DESCRIPTION

`df_derive_replace` computes new values for an existing column.
The column keeps its position.
The expression can read the old values.
Get your column pointer again afterwards.

| Argument | Meaning |
|---|---|
| `df` | The dataframe. |
| `name` | The column. |
| `T` | The new type. |
| `i` | A name for the row number. |
| `expression` | The new value of one row. |

It does nothing if the dataframe has already failed.

## RETURN VALUE

Nothing. Check `df_ok`.

## ERRORS

No such column, or memory runs out. Then `df_error` gives the message.

## CAVEATS

A null reads as 0, so it becomes a value. Use `df_derive_replace_where` to keep nulls.

## EXAMPLES

```c
{{#include ../../examples/columns-df_derive_replace.c}}
```

Output:

```text
{{#include ../../examples/columns-df_derive_replace.out}}
```

## SEE ALSO

[Columns](../columns.md)
