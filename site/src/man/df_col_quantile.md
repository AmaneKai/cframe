# df_col_quantile

## NAME

`df_col_quantile` - returns the quantile at position `q`, from 0 to 1

## SYNOPSIS

```c
#include "df.h"

double df_col_quantile(const void *col, double q)
```

## DESCRIPTION

`df_col_quantile` returns the quantile at position `q`, from 0 to 1.
It estimates between two values, as pandas does.

| Argument | Meaning |
|---|---|
| `col` | A numeric column. |
| `q` | A number from 0 to 1. |

## RETURN VALUE

The quantile.

## ERRORS

`q` is out of range: NaN. Then `df_error` gives the message.

## EXAMPLES

```c
{{#include ../../examples/statistics-df_col_quantile.c}}
```

Output:

```text
{{#include ../../examples/statistics-df_col_quantile.out}}
```

## SEE ALSO

[`df_col_sum`](df_col_sum.md), [`df_col_mean`](df_col_mean.md), [`df_col_min`](df_col_min.md), [`df_col_max`](df_col_max.md), [`df_col_std`](df_col_std.md), [`df_col_median`](df_col_median.md), [`df_col_sum_int`](df_col_sum_int.md), [`df_col_min_int`](df_col_min_int.md), [`df_col_max_int`](df_col_max_int.md), [`df_describe`](df_describe.md), [Statistics](../statistics.md)
