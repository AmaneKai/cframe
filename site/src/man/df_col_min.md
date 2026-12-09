# df_col_min

## NAME

`df_col_min` - returns the minimum, the smallest value

## SYNOPSIS

```c
#include "df.h"

df_val df_col_min(const void *col)
```

## DESCRIPTION

`df_col_min` returns the minimum, the smallest value.

| Argument | Meaning |
|---|---|
| `col` | A numeric column. |

## RETURN VALUE

The minimum. A whole number in `i` for an integer or date column, exact. A double in `f` for any other number column. Null for no values.

## ERRORS

The column is not numeric: null. It does not set a message for `df_error`.

## EXAMPLES

```c
{{#include ../../examples/statistics-df_col_min.c}}
```

Output:

```text
{{#include ../../examples/statistics-df_col_min.out}}
```

## SEE ALSO

[`df_col_sum`](df_col_sum.md), [`df_col_mean`](df_col_mean.md), [`df_col_max`](df_col_max.md), [`df_col_std`](df_col_std.md), [`df_col_median`](df_col_median.md), [`df_col_quantile`](df_col_quantile.md), [`df_describe`](df_describe.md), [Statistics](../statistics.md)
