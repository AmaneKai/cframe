# df_derive

## NAME

`df_derive` - adds a column that it computes row by row

## SYNOPSIS

```c
#include "df.h"

df_derive(df, name, T, i, expression)
```

## DESCRIPTION

`df_derive` adds a column that it computes row by row.
`T` is the new column type. `i` is the row number.
Check `df_ok` after it.

| Argument | Meaning |
|---|---|
| `df` | The dataframe. |
| `name` | The new name. |
| `T` | The new type. |
| `i` | A name for the row number. |
| `expression` | The value of one row. |

It does nothing if the dataframe has already failed.

## RETURN VALUE

Nothing. Check `df_ok`.

## ERRORS

The name is taken or memory runs out. Then `df_error` gives the message.

## CAVEATS

A null reads as 0. Use `df_derive_where` for columns with nulls.

## EXAMPLES

```c
{{#include ../../examples/columns-df_derive.c}}
```

Output:

```text
{{#include ../../examples/columns-df_derive.out}}
```

## SEE ALSO

[`df_add`](df_add.md), [`df_add_series`](df_add_series.md), [`df_derive_where`](df_derive_where.md), [`df_select`](df_select.md), [`df_drop`](df_drop.md), [`df_rename`](df_rename.md), [Columns](../columns.md)
