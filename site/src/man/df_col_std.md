# df_col_std

## NAME

`df_col_std` - returns the sample standard deviation

## SYNOPSIS

```c
#include "df.h"

double df_col_std(const void *col)
```

## DESCRIPTION

`df_col_std` returns the sample standard deviation. It divides by n - 1.
It returns NaN for fewer than two values.

| Argument | Meaning |
|---|---|
| `col` | A numeric column. |

## RETURN VALUE

The standard deviation. NaN for fewer than two values.

## ERRORS

The column is not numeric: NaN. It does not set a message for `df_error`.

## EXAMPLES

```c
{{#include ../../examples/statistics-df_col_std.c}}
```

Output:

```text
{{#include ../../examples/statistics-df_col_std.out}}
```

## SEE ALSO

[`df_col_sum`](df_col_sum.md), [`df_col_mean`](df_col_mean.md), [`df_col_min`](df_col_min.md), [`df_col_max`](df_col_max.md), [`df_col_median`](df_col_median.md), [`df_col_quantile`](df_col_quantile.md), [`df_col_sum_int`](df_col_sum_int.md), [`df_col_min_int`](df_col_min_int.md), [`df_col_max_int`](df_col_max_int.md), [`df_describe`](df_describe.md), [Statistics](../statistics.md)
