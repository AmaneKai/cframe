# df_drop

## NAME

`df_drop` - removes the named columns

## SYNOPSIS

```c
#include "df.h"

bool df_drop(df_t *df, name, ...)
```

## DESCRIPTION

`df_drop` removes the named columns.

| Argument | Meaning |
|---|---|
| `df` | The dataframe. |
| `...` | Column names. |

## RETURN VALUE

`true`.

## ERRORS

A name is missing: `false`. Then `df_error` gives the message.

## EXAMPLES

```c
{{#include ../../examples/columns-df_drop.c}}
```

Output:

```text
{{#include ../../examples/columns-df_drop.out}}
```

## SEE ALSO

[`df_add`](df_add.md), [`df_add_series`](df_add_series.md), [`df_derive`](df_derive.md), [`df_derive_where`](df_derive_where.md), [`df_select`](df_select.md), [`df_rename`](df_rename.md), [Columns](../columns.md)
