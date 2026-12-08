# df_cummax

## NAME

`df_cummax` - gives the largest value so far

## SYNOPSIS

```c
#include "df.h"

df_window_spec df_cummax(const char *col)
```

## DESCRIPTION

`df_cummax` gives the largest value so far in each group.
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
{{#include ../../examples/window-df_cummax.c}}
```

Output:

```text
{{#include ../../examples/window-df_cummax.out}}
```

## SEE ALSO

[`df_window`](df_window.md), [`df_cumsum`](df_cumsum.md), [`df_cummin`](df_cummin.md), [`df_row_number`](df_row_number.md), [`df_rank`](df_rank.md), [`df_lag`](df_lag.md), [Window functions](../window.md)
