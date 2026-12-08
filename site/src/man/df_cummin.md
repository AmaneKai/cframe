# df_cummin

## NAME

`df_cummin` - gives the smallest value so far

## SYNOPSIS

```c
#include "df.h"

df_window_spec df_cummin(const char *col)
```

## DESCRIPTION

`df_cummin` gives the smallest value so far in each group.
Pass it to `df_window`.
An integer column gives an exact `int64_t` result.

| Argument | Meaning |
|---|---|
| `col` | The column to read. |

## RETURN VALUE

A description for `df_window`.

## ERRORS

This function does not report errors.

## EXAMPLES

```c
{{#include ../../examples/window-df_cummin.c}}
```

Output:

```text
{{#include ../../examples/window-df_cummin.out}}
```

## SEE ALSO

[`df_window`](df_window.md), [`df_cumsum`](df_cumsum.md), [`df_cummax`](df_cummax.md), [`df_row_number`](df_row_number.md), [`df_rank`](df_rank.md), [`df_lag`](df_lag.md), [Window functions](../window.md)
