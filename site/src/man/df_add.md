# df_add

## NAME

`df_add` - moves a column into a dataframe

## SYNOPSIS

```c
#include "df.h"

bool df_add(df_t *df, const char *name, col)
```

## DESCRIPTION

`df_add` moves a column into a dataframe. The dataframe then owns it.
A column you built with `df_push` has no name until you add it.
The length must match the other columns. On failure, the column stays yours.

| Argument | Meaning |
|---|---|
| `df` | The dataframe. |
| `name` | The new name. |
| `col` | A column that no dataframe owns. |

## RETURN VALUE

`true`.

## ERRORS

The name is taken or the length differs: `false`. Then `df_error` gives the message.

## EXAMPLES

```c
{{#include ../../examples/columns-df_add.c}}
```

Output:

```text
{{#include ../../examples/columns-df_add.out}}
```

## SEE ALSO

[`df_add_series`](df_add_series.md), [`df_derive`](df_derive.md), [`df_derive_where`](df_derive_where.md), [`df_select`](df_select.md), [`df_drop`](df_drop.md), [`df_rename`](df_rename.md), [Columns](../columns.md)
