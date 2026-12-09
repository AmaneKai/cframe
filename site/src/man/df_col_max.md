# df_col_max

## NAME

`df_col_max` - returns the maximum, the largest value

## SYNOPSIS

```c
#include "df.h"

df_val df_col_max(const void *col)
```

## DESCRIPTION

`df_col_max` returns the maximum, the largest value.

| Argument | Meaning |
|---|---|
| `col` | A numeric column. |

## RETURN VALUE

The maximum. A whole number in `i` for an integer or date column, exact. A double in `f` for any other number column. Null for no values.

## ERRORS

The column is not numeric: null. It does not set a message for `df_error`.

## EXAMPLES

```c
{{#include ../../examples/statistics-df_col_max.c}}
```

Output:

```text
{{#include ../../examples/statistics-df_col_max.out}}
```

## SEE ALSO

[`df_col_sum`](df_col_sum.md), [`df_col_mean`](df_col_mean.md), [`df_col_min`](df_col_min.md), [`df_col_std`](df_col_std.md), [`df_col_median`](df_col_median.md), [`df_col_quantile`](df_col_quantile.md), [`df_describe`](df_describe.md), [Statistics](../statistics.md)
