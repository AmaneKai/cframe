# df_window

## NAME

`df_window` - adds a column computed from the other rows of a group

## SYNOPSIS

```c
#include "df.h"

bool df_window(df_t *df, const char *name, df_window_spec spec, const char *const *by)
```

## DESCRIPTION

`df_window` adds a column computed from the other rows of a group.
It uses the current row order, so sort first.
`by` names the group columns with `DF_COLS`, or is `NULL`.
Nulls and NaN give null.

| Argument | Meaning |
|---|---|
| `df` | The dataframe. |
| `name` | The new column name. |
| `spec` | What to compute. |
| `by` | The group columns, or `NULL`. |

## RETURN VALUE

`true`.

## ERRORS

A column is missing, has the wrong type, or the name is taken: `false`. Then `df_error` gives the message.

## EXAMPLES

```c
{{#include ../../examples/window-df_window.c}}
```

Output:

```text
{{#include ../../examples/window-df_window.out}}
```

## SEE ALSO

[`df_cumsum`](df_cumsum.md), [`df_cummin`](df_cummin.md), [`df_cummax`](df_cummax.md), [`df_row_number`](df_row_number.md), [`df_rank`](df_rank.md), [`df_lag`](df_lag.md), [Window functions](../window.md)
