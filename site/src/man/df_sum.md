# df_sum

## NAME

`df_sum` - adds the values of each group

## SYNOPSIS

```c
#include "df.h"

df_sum(col, alias)
```

## DESCRIPTION

`df_sum` adds the values of each group.

| Argument | Meaning |
|---|---|
| `col` | The column to read. |
| `alias` | The result column name. |

## RETURN VALUE

An `int64_t` column for an integer column.
A float column gives `double`.

## ERRORS

An integer sum that does not fit in `int64_t` fails, and `df_summarize` returns NULL.

## EXAMPLES

```c
{{#include ../../examples/group-df_sum.c}}
```

Output:

```text
{{#include ../../examples/group-df_sum.out}}
```

## SEE ALSO

[`df_summarize`](df_summarize.md), [`df_groupby`](df_groupby.md), [`df_count`](df_count.md), [`df_count_col`](df_count_col.md), [`df_mean`](df_mean.md), [`df_min`](df_min.md), [`df_max`](df_max.md), [`df_median`](df_median.md), [Group](../group.md)
