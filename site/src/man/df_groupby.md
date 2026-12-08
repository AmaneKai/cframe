# df_groupby

## NAME

`df_groupby` - groups by one column

## SYNOPSIS

```c
#include "df.h"

bool df_groupby(df_t *df, const char *key, aggregation, ...)
```

## DESCRIPTION

`df_groupby` groups by one column.

| Argument | Meaning |
|---|---|
| `df` | The dataframe. |
| `key` | The key column. |
| `...` | Aggregations. |

## RETURN VALUE

`true`. `df` holds the result.

## ERRORS

A column is missing or not numeric: `false`. Then `df_error` gives the message.

## CAVEATS

It replaces your dataframe with the result. Your old column pointers become invalid.

## EXAMPLES

```c
{{#include ../../examples/group-df_groupby.c}}
```

Output:

```text
{{#include ../../examples/group-df_groupby.out}}
```

## SEE ALSO

[`df_summarize`](df_summarize.md), [`df_count`](df_count.md), [`df_count_col`](df_count_col.md), [`df_sum`](df_sum.md), [`df_mean`](df_mean.md), [`df_min`](df_min.md), [`df_max`](df_max.md), [`df_median`](df_median.md), [`df_sum_int`](df_sum_int.md), [`df_min_int`](df_min_int.md), [`df_max_int`](df_max_int.md), [Group](../group.md)
