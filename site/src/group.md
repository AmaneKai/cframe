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
| [`df_sum_int`](man/df_sum_int.md) | adds integers exactly |
| [`df_min_int`](man/df_min_int.md) | returns the exact smallest integer |
| [`df_max_int`](man/df_max_int.md) | returns the exact largest integer |
| [`df_nunique`](man/df_nunique.md) | counts the different values of each group |

## Aggregations

Pass these to `df_summarize` or `df_groupby`. The last argument names the result column.
