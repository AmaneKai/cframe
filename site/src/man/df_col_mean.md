# df_col_mean

## NAME

`df_col_mean` - returns the mean, or average

## SYNOPSIS

```c
#include "df.h"

double df_col_mean(const void *col)
```

## DESCRIPTION

`df_col_mean` returns the mean, or average.

| Argument | Meaning |
|---|---|
| `col` | A numeric column. |

## RETURN VALUE

The mean. NaN for no values.

## ERRORS

The column is not numeric: NaN. It does not set a message for `df_error`.

## EXAMPLES

```c
{{#include ../../examples/statistics-df_col_mean.c}}
```

Output:

```text
{{#include ../../examples/statistics-df_col_mean.out}}
```

## SEE ALSO

[`df_col_sum`](df_col_sum.md), [`df_col_min`](df_col_min.md), [`df_col_max`](df_col_max.md), [`df_col_std`](df_col_std.md), [`df_col_median`](df_col_median.md), [`df_col_quantile`](df_col_quantile.md), [`df_col_sum_int`](df_col_sum_int.md), [`df_col_min_int`](df_col_min_int.md), [`df_col_max_int`](df_col_max_int.md), [`df_describe`](df_describe.md), [Statistics](../statistics.md)
