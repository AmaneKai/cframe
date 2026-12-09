# df_col_sum

## NAME

`df_col_sum` - returns the sum of the values

## SYNOPSIS

```c
#include "df.h"

df_val df_col_sum(const void *col)
```

## DESCRIPTION

`df_col_sum` returns the sum of the values.
For an integer column the sum is exact. A `double` would round above 2^53.

| Argument | Meaning |
|---|---|
| `col` | A numeric column. |

## RETURN VALUE

The sum as a `df_val`. For an integer or date column it is `DF_VAL_INT`, with the exact sum in `i`.
For any other number column it is `DF_VAL_FLOAT`, with the sum in `f`. For no values it is 0.
Null for a column that is not numeric, and for an integer sum that does not fit in `int64_t`.

## ERRORS

The column is not numeric: null, with no message for `df_error`.
The exact sum overflows `int64_t`: null. Then `df_error` gives the message.

## EXAMPLES

```c
{{#include ../../examples/statistics-df_col_sum.c}}
```

Output:

```text
{{#include ../../examples/statistics-df_col_sum.out}}
```

A whole-number sum stays exact:

```c
{{#include ../../examples/statistics-df_col_sum_exact.c}}
```

Output:

```text
{{#include ../../examples/statistics-df_col_sum_exact.out}}
```

## SEE ALSO

[`df_col_mean`](df_col_mean.md), [`df_col_min`](df_col_min.md), [`df_col_max`](df_col_max.md), [`df_col_std`](df_col_std.md), [`df_col_median`](df_col_median.md), [`df_col_quantile`](df_col_quantile.md), [`df_describe`](df_describe.md), [Statistics](../statistics.md)
