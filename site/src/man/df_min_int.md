# df_min_int

## NAME

`df_min_int` - returns the exact smallest integer

## SYNOPSIS

```c
#include "df.h"

df_min_int(col, alias)
```

## DESCRIPTION

`df_min_int` returns the exact smallest integer.

| Argument | Meaning |
|---|---|
| `col` | The column to read. |
| `alias` | The result column name. |

## RETURN VALUE

An `int64_t` column.

## ERRORS

This function does not report errors.

## EXAMPLES

```c
{{#include ../../examples/group-df_min_int.c}}
```

Output:

```text
{{#include ../../examples/group-df_min_int.out}}
```

## SEE ALSO

[`df_summarize`](df_summarize.md), [`df_groupby`](df_groupby.md), [`df_count`](df_count.md), [`df_count_col`](df_count_col.md), [`df_sum`](df_sum.md), [`df_mean`](df_mean.md), [`df_min`](df_min.md), [`df_max`](df_max.md), [`df_median`](df_median.md), [`df_sum_int`](df_sum_int.md), [`df_max_int`](df_max_int.md), [Group](../group.md)
