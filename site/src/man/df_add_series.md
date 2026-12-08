# df_add_series

## NAME

`df_add_series` - makes a column and adds it in one step

## SYNOPSIS

```c
#include "df.h"

bool df_add_series(df_t *df, const char *name, T, ...)
```

## DESCRIPTION

`df_add_series` makes a column and adds it in one step.
It frees the new column if the add fails.

| Argument | Meaning |
|---|---|
| `df` | The dataframe. |
| `name` | The new name. |
| `T` | The type. |
| `...` | The values. |

## RETURN VALUE

`true`.

## ERRORS

The name is taken or the length differs: `false`. Then `df_error` gives the message.

## EXAMPLES

```c
{{#include ../../examples/columns-df_add_series.c}}
```

Output:

```text
{{#include ../../examples/columns-df_add_series.out}}
```

## SEE ALSO

[`df_add`](df_add.md), [`df_derive`](df_derive.md), [`df_derive_where`](df_derive_where.md), [`df_select`](df_select.md), [`df_drop`](df_drop.md), [`df_rename`](df_rename.md), [Columns](../columns.md)
