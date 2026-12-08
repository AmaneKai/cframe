# Rows

These functions change the rows of a dataframe in place.
On failure they return `false`, and `df_ok` returns `false` after that.

| Name | What it does |
|---|---|
| [`df_filter`](man/df_filter.md) | keeps the rows where the expression is true |
| [`df_head`](man/df_head.md) | keeps the first `n` rows |
| [`df_tail`](man/df_tail.md) | keeps the last `n` rows |
| [`df_slice`](man/df_slice.md) | keeps `count` rows, starting at row `offset` |
| [`df_sort`](man/df_sort.md) | sorts rows by one column |
| [`df_sort_by`](man/df_sort_by.md) | sorts rows by several columns |
| [`df_asc`](man/df_asc.md) | makes a sort key for ascending order, for `df_sort_by` |
| [`df_desc`](man/df_desc.md) | makes a sort key for descending order, for `df_sort_by` |
| [`df_drop_nulls`](man/df_drop_nulls.md) | removes rows that have a null in the named columns |
| [`df_drop_any_null`](man/df_drop_any_null.md) | removes rows that have a null in any column |
| [`df_top`](man/df_top.md) | keeps the rows with the smallest or largest values |
| [`df_append`](man/df_append.md) | adds the rows of one dataframe below another |
| [`df_shrink`](man/df_shrink.md) | frees the memory that removed rows left behind |
