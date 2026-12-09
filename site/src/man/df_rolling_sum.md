# df_rolling_sum

## NAME

`df_rolling_sum` - gives the sum of the last rows

## SYNOPSIS

```c
#include "df.h"

df_window_spec df_rolling_sum(const char *col, size_t w)
```

## DESCRIPTION

`df_rolling_sum` gives the sum of the last `w` rows of the group.
It is null until `w` values are present.
An infinity or a huge value does not spoil later sums.
Pass it to `df_window`.

| Argument | Meaning |
|---|---|
| `col` | The column to read. |
| `w` | The number of rows. |

## RETURN VALUE

A description for `df_window`.

## ERRORS

This function does not report errors.

## EXAMPLES

```c
{{#include ../../examples/window-df_rolling_sum.c}}
```

Output:

```text
{{#include ../../examples/window-df_rolling_sum.out}}
```

## SEE ALSO

[`df_window`](df_window.md), [`df_cumsum`](df_cumsum.md), [`df_cummin`](df_cummin.md), [`df_cummax`](df_cummax.md), [`df_row_number`](df_row_number.md), [`df_rank`](df_rank.md), [Window functions](../window.md)
