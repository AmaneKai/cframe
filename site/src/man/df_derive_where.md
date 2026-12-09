# df_derive_where

## NAME

`df_derive_where` - adds a computed column with nulls where a condition is false

## SYNOPSIS

```c
#include "df.h"

df_derive_where(df, name, T, i, condition, expression)
```

## DESCRIPTION

`df_derive_where` adds a computed column with nulls where a condition is false.
In all other ways it works like `df_derive`.

| Argument | Meaning |
|---|---|
| `df` | The dataframe. |
| `name` | The new name. |
| `T` | The new type. |
| `i` | A name for the row number. |
| `condition` | Where it is false, the value is null. |
| `expression` | The value of one row. |

It does nothing if the dataframe has already failed.

## RETURN VALUE

Nothing. Check `df_ok`.

## ERRORS

The name is taken or memory runs out. Then `df_error` gives the message.

## EXAMPLES

```c
{{#include ../../examples/columns-df_derive_where.c}}
```

Output:

```text
{{#include ../../examples/columns-df_derive_where.out}}
```

## SEE ALSO

[`df_add`](df_add.md), [`df_add_series`](df_add_series.md), [`df_derive`](df_derive.md), [`df_select`](df_select.md), [`df_drop`](df_drop.md), [`df_rename`](df_rename.md), [Columns](../columns.md)
