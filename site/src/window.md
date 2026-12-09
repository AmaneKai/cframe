# Window functions

A window function gives each row a result from the rows of its group.

| Name | What it does |
|---|---|
| [`df_window`](man/df_window.md) | adds a column computed from the other rows of a group |
| [`df_cumsum`](man/df_cumsum.md) | adds up the values so far |
| [`df_cummin`](man/df_cummin.md) | gives the smallest value so far |
| [`df_cummax`](man/df_cummax.md) | gives the largest value so far |
| [`df_row_number`](man/df_row_number.md) | numbers the rows of each group from 1 |
| [`df_rank`](man/df_rank.md) | ranks the values of each group |
| [`df_lag`](man/df_lag.md) | gives the value from an earlier row |
| [`df_lead`](man/df_lead.md) | gives the value from a later row |
| [`df_rolling_sum`](man/df_rolling_sum.md) | gives the sum of the last rows |
| [`df_rolling_mean`](man/df_rolling_mean.md) | gives the mean of the last rows |
| [`df_group_sum`](man/df_group_sum.md) | puts the sum of a group on each of its rows |
| [`df_group_mean`](man/df_group_mean.md) | puts the mean of a group on each of its rows |
| [`df_group_min`](man/df_group_min.md) | puts the smallest value of a group on each of its rows |
| [`df_group_max`](man/df_group_max.md) | puts the largest value of a group on each of its rows |
