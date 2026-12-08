# df_describe

## NAME

`df_describe` - prints a summary of every column

## SYNOPSIS

```c
#include "df.h"

void df_describe(const df_t *df)
```

## DESCRIPTION

`df_describe` prints a summary of every column.

| Argument | Meaning |
|---|---|
| `df` | The dataframe. |

## RETURN VALUE

Nothing. It prints a table.

## ERRORS

This function does not report errors.

## EXAMPLES

```c
{{#include ../../examples/statistics-df_describe.c}}
```

Output:

```text
{{#include ../../examples/statistics-df_describe.out}}
```

## SEE ALSO

[`df_col_sum`](df_col_sum.md), [`df_col_mean`](df_col_mean.md), [`df_col_min`](df_col_min.md), [`df_col_max`](df_col_max.md), [`df_col_std`](df_col_std.md), [`df_col_median`](df_col_median.md), [`df_col_quantile`](df_col_quantile.md), [`df_col_sum_int`](df_col_sum_int.md), [`df_col_min_int`](df_col_min_int.md), [`df_col_max_int`](df_col_max_int.md), [Statistics](../statistics.md)
