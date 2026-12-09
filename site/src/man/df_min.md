# df_min

## NAME

`df_min` - returns the smallest value of each group

## SYNOPSIS

```c
#include "df.h"

df_min(col, alias)
```

## DESCRIPTION

`df_min` returns the smallest value of each group.

| Argument | Meaning |
|---|---|
| `col` | The column to read. |
| `alias` | The result column name. |

## RETURN VALUE

An `int64_t` column for an integer column, and a date column for a date column.
A float column gives `double`.

## ERRORS

This function does not report errors.

## EXAMPLES

```c
{{#include ../../examples/group-df_min.c}}
```

Output:

```text
{{#include ../../examples/group-df_min.out}}
```

## SEE ALSO

[`df_summarize`](df_summarize.md), [`df_groupby`](df_groupby.md), [`df_count`](df_count.md), [`df_count_col`](df_count_col.md), [`df_sum`](df_sum.md), [`df_mean`](df_mean.md), [`df_max`](df_max.md), [`df_median`](df_median.md), [Group](../group.md)
