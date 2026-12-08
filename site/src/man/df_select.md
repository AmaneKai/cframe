# df_select

## NAME

`df_select` - keeps only the named columns, in your order

## SYNOPSIS

```c
#include "df.h"

bool df_select(df_t *df, name, ...)
```

## DESCRIPTION

`df_select` keeps only the named columns, in your order.

| Argument | Meaning |
|---|---|
| `df` | The dataframe. |
| `...` | Column names. |

## RETURN VALUE

`true`.

## ERRORS

A name is missing or repeated: `false`. Then `df_error` gives the message.

## EXAMPLES

```c
{{#include ../../examples/columns-df_select.c}}
```

Output:

```text
{{#include ../../examples/columns-df_select.out}}
```

## SEE ALSO

[`df_add`](df_add.md), [`df_add_series`](df_add_series.md), [`df_derive`](df_derive.md), [`df_derive_where`](df_derive_where.md), [`df_drop`](df_drop.md), [`df_rename`](df_rename.md), [Columns](../columns.md)
