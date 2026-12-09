# Columns

These functions add, remove and rename columns.
A name can be used once. On failure, `df_ok` returns `false` after that.

| Name | What it does |
|---|---|
| [`df_add`](man/df_add.md) | moves a column into a dataframe |
| [`df_add_series`](man/df_add_series.md) | makes a column and adds it in one step |
| [`df_derive`](man/df_derive.md) | adds a column that it computes row by row |
| [`df_derive_where`](man/df_derive_where.md) | adds a computed column with nulls where a condition is false |
| [`df_select`](man/df_select.md) | keeps only the named columns, in your order |
| [`df_drop`](man/df_drop.md) | removes the named columns |
| [`df_rename`](man/df_rename.md) | changes the name of one column |
| [`df_replace`](man/df_replace.md) | puts a new column in the place of an old one |
| [`df_derive_replace`](man/df_derive_replace.md) | computes new values for an existing column |
| [`df_derive_replace_where`](man/df_derive_replace_where.md) | computes new values for an existing column, with nulls where a condition is false |
| [`df_derive_format`](man/df_derive_format.md) | makes a text column with a printf format |
| [`df_derive_format_where`](man/df_derive_format_where.md) | makes a text column with a printf format, with nulls where a condition is false |
