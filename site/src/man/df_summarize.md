# df_summarize

## NAME

`df_summarize` - groups by one or more columns

## SYNOPSIS

```c
#include "df.h"

df_t *df_summarize(const df_t *df, keys, aggregation, ...)
```

## DESCRIPTION

`df_summarize` groups by one or more columns. It returns a new dataframe.
Your dataframe does not change. It returns `NULL` on failure.
Groups keep the order of first appearance. Null keys form their own group.

| Argument | Meaning |
|---|---|
| `df` | The dataframe. |
| `keys` | Key columns, written with `DF_COLS`. |
| `...` | Aggregations. |

## RETURN VALUE

A new dataframe that you free.

## ERRORS

A column is missing or not numeric: `NULL`. Then `df_error` gives the message.

## EXAMPLES

```c
{{#include ../../examples/group-df_summarize.c}}
```

Output:

```text
{{#include ../../examples/group-df_summarize.out}}
```

## SEE ALSO

[`df_groupby`](df_groupby.md), [`df_count`](df_count.md), [`df_count_col`](df_count_col.md), [`df_sum`](df_sum.md), [`df_mean`](df_mean.md), [`df_min`](df_min.md), [`df_max`](df_max.md), [`df_median`](df_median.md), [`df_sum_int`](df_sum_int.md), [`df_min_int`](df_min_int.md), [`df_max_int`](df_max_int.md), [Group](../group.md)
