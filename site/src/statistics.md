# Statistics

These functions compute one number from a column. They skip nulls and NaN.
For a column that is not numeric, the sum is 0 and the others are NaN.

| Name | What it does |
|---|---|
| [`df_col_sum`](man/df_col_sum.md) | returns the sum of the values |
| [`df_col_mean`](man/df_col_mean.md) | returns the mean, or average |
| [`df_col_min`](man/df_col_min.md) | returns the minimum, the smallest value |
| [`df_col_max`](man/df_col_max.md) | returns the maximum, the largest value |
| [`df_col_std`](man/df_col_std.md) | returns the sample standard deviation |
| [`df_col_median`](man/df_col_median.md) | returns the median, the middle value |
| [`df_col_quantile`](man/df_col_quantile.md) | returns the quantile at position `q`, from 0 to 1 |
| [`df_col_sum_int`](man/df_col_sum_int.md) | adds an integer column exactly |
| [`df_col_min_int`](man/df_col_min_int.md) | returns the smallest value exactly |
| [`df_col_max_int`](man/df_col_max_int.md) | returns the largest value exactly |
| [`df_describe`](man/df_describe.md) | prints a summary of every column |
| [`df_col_nunique`](man/df_col_nunique.md) | counts the different values of a column |
