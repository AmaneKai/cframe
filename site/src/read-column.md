# Read a column

These functions and macros get information from dataframes and columns.

| Name | What it does |
|---|---|
| [`df_col`](man/df_col.md) | returns a column as a typed array |
| [`df_col_at`](man/df_col_at.md) | returns the column at a position |
| [`df_nrows`](man/df_nrows.md) | returns the number of rows |
| [`df_len`](man/df_len.md) | returns the number of values in a column |
| [`df_cap`](man/df_cap.md) | returns how many values fit before the column needs more memory |
| [`df_null_count`](man/df_null_count.md) | returns the number of nulls in a column |
| [`df_col_name`](man/df_col_name.md) | returns the name of a column |
| [`df_is_null`](man/df_is_null.md) | returns `true` if row `i` is null |
| [`df_print`](man/df_print.md) | prints a table |
| [`df_print_with`](man/df_print_with.md) | prints a table with your number format |
| [`df_col_type`](man/df_col_type.md) | returns the element type of a column |
| [`df_require_col`](man/df_require_col.md) | returns a column, or marks the dataframe as failed |
