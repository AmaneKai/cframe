# df_rename

## NAME

`df_rename` - changes the name of one column

## SYNOPSIS

```c
#include "df.h"

bool df_rename(df_t *df, const char *old_name, const char *new_name)
```

## DESCRIPTION

`df_rename` changes the name of one column. The new name must be free.

| Argument | Meaning |
|---|---|
| `df` | The dataframe. |
| `old_name` | The current name. |
| `new_name` | The new name. |

## RETURN VALUE

`true`.

## ERRORS

The old name is missing or the new one is taken: `false`. Then `df_error` gives the message.

## EXAMPLES

```c
{{#include ../../examples/columns-df_rename.c}}
```

Output:

```text
{{#include ../../examples/columns-df_rename.out}}
```

## SEE ALSO

[`df_add`](df_add.md), [`df_add_series`](df_add_series.md), [`df_derive`](df_derive.md), [`df_derive_where`](df_derive_where.md), [`df_select`](df_select.md), [`df_drop`](df_drop.md), [Columns](../columns.md)
