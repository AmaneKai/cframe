# df_col_sum

## NAME

`df_col_sum` - returns the sum of the values

## SYNOPSIS

```c
#include "df.h"

double df_col_sum(const void *col)
```

## DESCRIPTION

`df_col_sum` returns the sum of the values.

| Argument | Meaning |
|---|---|
| `col` | A numeric column. |

## RETURN VALUE

The sum. 0 for no values, or for a column that is not numeric.

## ERRORS

The column is not numeric: 0. It does not set a message for `df_error`.

## EXAMPLES

```c
{{#include ../../examples/statistics-df_col_sum.c}}
```

Output:

```text
{{#include ../../examples/statistics-df_col_sum.out}}
```

## SEE ALSO

[`df_col_mean`](df_col_mean.md), [`df_col_min`](df_col_min.md), [`df_col_max`](df_col_max.md), [`df_col_std`](df_col_std.md), [`df_col_median`](df_col_median.md), [`df_col_quantile`](df_col_quantile.md), [`df_col_sum_int`](df_col_sum_int.md), [`df_col_min_int`](df_col_min_int.md), [`df_col_max_int`](df_col_max_int.md), [`df_describe`](df_describe.md), [Statistics](../statistics.md)
