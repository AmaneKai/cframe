# df_col_median

## NAME

`df_col_median` - returns the median, the middle value

## SYNOPSIS

```c
#include "df.h"

double df_col_median(const void *col)
```

## DESCRIPTION

`df_col_median` returns the median, the middle value.

| Argument | Meaning |
|---|---|
| `col` | A numeric column. |

## RETURN VALUE

The median. NaN for no values.

## ERRORS

The column is not numeric: NaN. Then `df_error` gives the message.

## EXAMPLES

```c
{{#include ../../examples/statistics-df_col_median.c}}
```

Output:

```text
{{#include ../../examples/statistics-df_col_median.out}}
```

## SEE ALSO

[`df_col_sum`](df_col_sum.md), [`df_col_mean`](df_col_mean.md), [`df_col_min`](df_col_min.md), [`df_col_max`](df_col_max.md), [`df_col_std`](df_col_std.md), [`df_col_quantile`](df_col_quantile.md), [`df_col_sum_int`](df_col_sum_int.md), [`df_col_min_int`](df_col_min_int.md), [`df_col_max_int`](df_col_max_int.md), [`df_describe`](df_describe.md), [Statistics](../statistics.md)
