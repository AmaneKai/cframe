# Make and free

These functions create dataframes and columns, and free them.

| Name | What it does |
|---|---|
| [`df_new`](man/df_new.md) | makes an empty dataframe |
| [`df_free`](man/df_free.md) | frees the dataframe, its columns and its strings |
| [`df_clone`](man/df_clone.md) | makes a copy that you can change on its own |
| [`df_series`](man/df_series.md) | makes one named column of type `T` from a list of values |
| [`df_from`](man/df_from.md) | makes a dataframe from named columns of equal length |
| [`DF_NULL`](man/DF_NULL.md) | marks a missing value in `df_series`, `df_push` and `df_set` |
| [`df_push`](man/df_push.md) | adds one value to a column that no dataframe owns |
| [`df_push_null`](man/df_push_null.md) | adds a missing value to a column |
| [`df_col_free`](man/df_col_free.md) | frees a column that is not in a dataframe |
