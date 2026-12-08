# df_col_sum_int

## NAME

`df_col_sum_int` - adds an integer column exactly

## SYNOPSIS

```c
#include "df.h"

bool df_col_sum_int(const void *col, int64_t *out)
```

## DESCRIPTION

`df_col_sum_int` adds an integer column exactly.
A `double` result rounds large integers. It returns `false` on overflow.

| Argument | Meaning |
|---|---|
| `col` | An integer column. |
| `out` | Where the result goes. |

## RETURN VALUE

`true`.

## ERRORS

Overflow, or not an integer column: `false`. Then `df_error` gives the message.

## EXAMPLES

```c
{{#include ../../examples/statistics-df_col_sum_int.c}}
```

Output:

```text
{{#include ../../examples/statistics-df_col_sum_int.out}}
```

## SEE ALSO

[`df_col_sum`](df_col_sum.md), [`df_col_mean`](df_col_mean.md), [`df_col_min`](df_col_min.md), [`df_col_max`](df_col_max.md), [`df_col_std`](df_col_std.md), [`df_col_median`](df_col_median.md), [`df_col_quantile`](df_col_quantile.md), [`df_col_min_int`](df_col_min_int.md), [`df_col_max_int`](df_col_max_int.md), [`df_describe`](df_describe.md), [Statistics](../statistics.md)
