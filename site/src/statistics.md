# Statistics

These functions compute one number from a column. They skip nulls and NaN.
Each returns a `df_val`: a whole number, a decimal or null.
A column that is not numeric, or has no value, gives null.

For an integer or date column, `sum`, `min` and `max` are exact whole numbers. Read `i`.
For any other number column, and for every other function here, read `f`.
To get a `double` in every case, use `df_val_f64`. It turns null into NaN.

| Name | What it does |
|---|---|
| [`df_col_sum`](man/df_col_sum.md) | returns the sum of the values |
| [`df_col_mean`](man/df_col_mean.md) | returns the mean, or average |
| [`df_col_min`](man/df_col_min.md) | returns the minimum, the smallest value |
| [`df_col_max`](man/df_col_max.md) | returns the maximum, the largest value |
| [`df_col_std`](man/df_col_std.md) | returns the sample standard deviation |
| [`df_col_median`](man/df_col_median.md) | returns the median, the middle value |
| [`df_col_quantile`](man/df_col_quantile.md) | returns the quantile at position `q`, from 0 to 1 |
| [`df_describe`](man/df_describe.md) | prints a summary of every column |
| [`df_col_nunique`](man/df_col_nunique.md) | counts the different values of a column |
