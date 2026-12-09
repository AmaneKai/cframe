# Group

These functions group rows (group by) that share a key and compute one result for each group.

| Name | What it does |
|---|---|
| [`df_summarize`](man/df_summarize.md) | groups by one or more columns |
| [`df_groupby`](man/df_groupby.md) | groups by one column |
| [`df_count`](man/df_count.md) | returns the count of rows in each group |
| [`df_count_col`](man/df_count_col.md) | counts the values that are not null |
| [`df_sum`](man/df_sum.md) | adds the values of each group |
| [`df_mean`](man/df_mean.md) | returns the average of each group |
| [`df_min`](man/df_min.md) | returns the smallest value of each group |
| [`df_max`](man/df_max.md) | returns the largest value of each group |
| [`df_median`](man/df_median.md) | returns the median of each group |
| [`df_nunique`](man/df_nunique.md) | counts the different values of each group |

## Aggregations

Pass these to `df_summarize` or `df_groupby`. The last argument names the result column.

## Result types

`df_sum`, `df_min` and `df_max` of an integer column give an exact `int64_t` column.
The min or max of a date column is a date column.
A float column gives `double`, and so do `df_mean` and `df_median`.
An integer sum that does not fit in `int64_t` makes the call return NULL.
