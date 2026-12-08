# df_count

## NAME

`df_count` - returns the count of rows in each group

## SYNOPSIS

```c
#include "df.h"

df_count(alias)
```

## DESCRIPTION

`df_count` returns the count of rows in each group.

| Argument | Meaning |
|---|---|
| `alias` | The result column name. |

## RETURN VALUE

An `int64_t` column.

## ERRORS

This function does not report errors.

## EXAMPLES

```c
{{#include ../../examples/group-df_count.c}}
```

Output:

```text
{{#include ../../examples/group-df_count.out}}
```

## SEE ALSO

[`df_summarize`](df_summarize.md), [`df_groupby`](df_groupby.md), [`df_count_col`](df_count_col.md), [`df_sum`](df_sum.md), [`df_mean`](df_mean.md), [`df_min`](df_min.md), [`df_max`](df_max.md), [`df_median`](df_median.md), [`df_sum_int`](df_sum_int.md), [`df_min_int`](df_min_int.md), [`df_max_int`](df_max_int.md), [Group](../group.md)
