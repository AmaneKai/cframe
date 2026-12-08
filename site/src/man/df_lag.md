# df_lag

## NAME

`df_lag` - gives the value from an earlier row

## SYNOPSIS

```c
#include "df.h"

df_window_spec df_lag(const char *col, size_t k)
```

## DESCRIPTION

`df_lag` gives the value from `k` rows earlier in the group.
Pass it to `df_window`.

| Argument | Meaning |
|---|---|
| `col` | The column to read. |
| `k` | How many rows back. |

## RETURN VALUE

A description for `df_window`.

## ERRORS

This function does not report errors.

## EXAMPLES

```c
{{#include ../../examples/window-df_lag.c}}
```

Output:

```text
{{#include ../../examples/window-df_lag.out}}
```

## SEE ALSO

[`df_window`](df_window.md), [`df_cumsum`](df_cumsum.md), [`df_cummin`](df_cummin.md), [`df_cummax`](df_cummax.md), [`df_row_number`](df_row_number.md), [`df_rank`](df_rank.md), [Window functions](../window.md)
