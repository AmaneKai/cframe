# df_median

## NAME

`df_median` - returns the median of each group

## SYNOPSIS

```c
#include "df.h"

df_median(col, alias)
```

## DESCRIPTION

`df_median` returns the median of each group.

| Argument | Meaning |
|---|---|
| `col` | The column to read. |
| `alias` | The result column name. |

## RETURN VALUE

A `double` column.

## ERRORS

This function does not report errors.

## EXAMPLES

```c
{{#include ../../examples/group-df_median.c}}
```

Output:

```text
{{#include ../../examples/group-df_median.out}}
```

## SEE ALSO

[`df_summarize`](df_summarize.md), [`df_groupby`](df_groupby.md), [`df_count`](df_count.md), [`df_count_col`](df_count_col.md), [`df_sum`](df_sum.md), [`df_mean`](df_mean.md), [`df_min`](df_min.md), [`df_max`](df_max.md), [`df_sum_int`](df_sum_int.md), [`df_min_int`](df_min_int.md), [`df_max_int`](df_max_int.md), [Group](../group.md)
