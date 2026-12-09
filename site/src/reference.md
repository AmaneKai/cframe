# All functions

Every public name has its own manual page, in alphabetical order.

| Name | What it does |
|---|---|
| [`df_add`](man/df_add.md) | moves a column into a dataframe |
| [`df_add_series`](man/df_add_series.md) | makes a column and adds it in one step |
| [`df_append`](man/df_append.md) | adds the rows of one dataframe below another |
| [`df_asc`](man/df_asc.md) | makes a sort key for ascending order, for `df_sort_by` |
| [`df_cap`](man/df_cap.md) | returns how many values fit before the column needs more memory |
| [`df_chunks_close`](man/df_chunks_close.md) | closes a reader and frees it |
| [`df_chunks_csv`](man/df_chunks_csv.md) | opens a CSV file to read it in parts |
| [`df_chunks_next`](man/df_chunks_next.md) | returns the next part of a file |
| [`df_chunks_ok`](man/df_chunks_ok.md) | tells whether reading in parts worked |
| [`df_chunks_parquet`](man/df_chunks_parquet.md) | opens a Parquet file to read it in parts |
| [`df_chunks_skipped`](man/df_chunks_skipped.md) | returns how many row groups were not read |
| [`df_clone`](man/df_clone.md) | makes a copy that you can change on its own |
| [`df_col`](man/df_col.md) | returns a column as a typed array |
| [`df_col_at`](man/df_col_at.md) | returns the column at a position |
| [`df_col_free`](man/df_col_free.md) | frees a column that is not in a dataframe |
| [`df_col_max`](man/df_col_max.md) | returns the maximum, the largest value |
| [`df_col_max_int`](man/df_col_max_int.md) | returns the largest value exactly |
| [`df_col_mean`](man/df_col_mean.md) | returns the mean, or average |
| [`df_col_median`](man/df_col_median.md) | returns the median, the middle value |
| [`df_col_min`](man/df_col_min.md) | returns the minimum, the smallest value |
| [`df_col_min_int`](man/df_col_min_int.md) | returns the smallest value exactly |
| [`df_col_name`](man/df_col_name.md) | returns the name of a column |
| [`df_col_nunique`](man/df_col_nunique.md) | counts the different values of a column |
| [`df_col_quantile`](man/df_col_quantile.md) | returns the quantile at position `q`, from 0 to 1 |
| [`df_col_std`](man/df_col_std.md) | returns the sample standard deviation |
| [`df_col_sum`](man/df_col_sum.md) | returns the sum of the values |
| [`df_col_sum_int`](man/df_col_sum_int.md) | adds an integer column exactly |
| [`df_col_type`](man/df_col_type.md) | returns the element type of a column |
| [`DF_COLS`](man/DF_COLS.md) | writes a list of names |
| [`df_count`](man/df_count.md) | returns the count of rows in each group |
| [`df_count_col`](man/df_count_col.md) | counts the values that are not null |
| [`df_cummax`](man/df_cummax.md) | gives the largest value so far |
| [`df_cummin`](man/df_cummin.md) | gives the smallest value so far |
| [`df_cumsum`](man/df_cumsum.md) | adds up the values so far |
| [`df_date_from_unix`](man/df_date_from_unix.md) | turns Unix seconds into a date |
| [`df_date_unix`](man/df_date_unix.md) | turns a date into Unix seconds |
| [`df_date_ymd`](man/df_date_ymd.md) | builds a date from a year, a month and a day |
| [`df_datetime_from_unix`](man/df_datetime_from_unix.md) | turns Unix seconds into a datetime |
| [`df_datetime_unix`](man/df_datetime_unix.md) | turns a datetime into Unix seconds |
| [`df_datetime_ymd_hms`](man/df_datetime_ymd_hms.md) | builds a datetime from a date and a time |
| [`df_day`](man/df_day.md) | returns the day of the month |
| [`df_derive`](man/df_derive.md) | adds a column that it computes row by row |
| [`df_derive_format`](man/df_derive_format.md) | makes a text column with a printf format |
| [`df_derive_format_where`](man/df_derive_format_where.md) | makes a text column with a printf format, with nulls where a condition is false |
| [`df_derive_replace`](man/df_derive_replace.md) | computes new values for an existing column |
| [`df_derive_replace_where`](man/df_derive_replace_where.md) | computes new values for an existing column, with nulls where a condition is false |
| [`df_derive_where`](man/df_derive_where.md) | adds a computed column with nulls where a condition is false |
| [`df_desc`](man/df_desc.md) | makes a sort key for descending order, for `df_sort_by` |
| [`df_describe`](man/df_describe.md) | prints a summary of every column |
| [`df_drop`](man/df_drop.md) | removes the named columns |
| [`df_drop_any_null`](man/df_drop_any_null.md) | removes rows that have a null in any column |
| [`df_drop_nulls`](man/df_drop_nulls.md) | removes rows that have a null in the named columns |
| [`df_error`](man/df_error.md) | returns a message about the latest failure in this thread |
| [`df_error_of`](man/df_error_of.md) | returns why a dataframe failed first |
| [`df_fill_null`](man/df_fill_null.md) | replaces every null in a column with one value |
| [`df_fill_null_from`](man/df_fill_null_from.md) | fills nulls with the values of another column |
| [`df_filter`](man/df_filter.md) | keeps the rows where the expression is true |
| [`df_free`](man/df_free.md) | frees the dataframe, its columns and its strings |
| [`df_from`](man/df_from.md) | makes a dataframe from named columns of equal length |
| [`df_group_max`](man/df_group_max.md) | puts the largest value of a group on each of its rows |
| [`df_group_mean`](man/df_group_mean.md) | puts the mean of a group on each of its rows |
| [`df_group_min`](man/df_group_min.md) | puts the smallest value of a group on each of its rows |
| [`df_group_sum`](man/df_group_sum.md) | puts the sum of a group on each of its rows |
| [`df_groupby`](man/df_groupby.md) | groups by one column |
| [`df_head`](man/df_head.md) | keeps the first `n` rows |
| [`df_hour`](man/df_hour.md) | returns the hour, from 0 to 23 |
| [`df_is_null`](man/df_is_null.md) | returns `true` if row `i` is null |
| [`df_join`](man/df_join.md) | matches rows with the same key |
| [`df_join_on`](man/df_join_on.md) | matches rows on several key columns |
| [`df_keep_any`](man/df_keep_any.md) | keeps the rows that pass at least one condition |
| [`df_keep_where`](man/df_keep_where.md) | keeps the rows that pass conditions |
| [`df_lag`](man/df_lag.md) | gives the value from an earlier row |
| [`df_lead`](man/df_lead.md) | gives the value from a later row |
| [`df_len`](man/df_len.md) | returns the number of values in a column |
| [`df_max`](man/df_max.md) | returns the largest value of each group |
| [`df_max_int`](man/df_max_int.md) | returns the exact largest integer |
| [`df_mean`](man/df_mean.md) | returns the average of each group |
| [`df_median`](man/df_median.md) | returns the median of each group |
| [`df_microsecond`](man/df_microsecond.md) | returns the microseconds after the second |
| [`df_min`](man/df_min.md) | returns the smallest value of each group |
| [`df_min_int`](man/df_min_int.md) | returns the exact smallest integer |
| [`df_minute`](man/df_minute.md) | returns the minute |
| [`df_month`](man/df_month.md) | returns the month, from 1 to 12 |
| [`df_new`](man/df_new.md) | makes an empty dataframe |
| [`df_nrows`](man/df_nrows.md) | returns the number of rows |
| [`DF_NULL`](man/DF_NULL.md) | marks a missing value in `df_series`, `df_push` and `df_set` |
| [`df_null_count`](man/df_null_count.md) | returns the number of nulls in a column |
| [`df_nunique`](man/df_nunique.md) | counts the different values of each group |
| [`df_ok`](man/df_ok.md) | returns `false` if any change to the dataframe failed |
| [`df_parse_date`](man/df_parse_date.md) | turns text into a date |
| [`df_parse_datetime`](man/df_parse_datetime.md) | turns text into a datetime |
| [`df_print`](man/df_print.md) | prints a table |
| [`df_print_with`](man/df_print_with.md) | prints a table with your number format |
| [`df_push`](man/df_push.md) | adds one value to a column that no dataframe owns |
| [`df_push_null`](man/df_push_null.md) | adds a missing value to a column |
| [`df_rank`](man/df_rank.md) | ranks the values of each group |
| [`df_read`](man/df_read.md) | reads a CSV file or a Parquet file |
| [`df_read_csv`](man/df_read_csv.md) | reads a CSV file with a header row |
| [`df_read_csv_mem`](man/df_read_csv_mem.md) | reads CSV text that is already in memory |
| [`df_read_csv_mem_opts`](man/df_read_csv_mem_opts.md) | reads CSV text in memory, with options |
| [`df_read_csv_opts`](man/df_read_csv_opts.md) | reads a CSV file with options |
| [`df_read_parquet`](man/df_read_parquet.md) | reads a Parquet file |
| [`df_read_parquet_mem`](man/df_read_parquet_mem.md) | reads Parquet bytes that are already in memory |
| [`df_read_parquet_opts`](man/df_read_parquet_opts.md) | reads some columns or some rows |
| [`df_rename`](man/df_rename.md) | changes the name of one column |
| [`df_replace`](man/df_replace.md) | puts a new column in the place of an old one |
| [`df_require_col`](man/df_require_col.md) | returns a column, or marks the dataframe as failed |
| [`df_rolling_mean`](man/df_rolling_mean.md) | gives the mean of the last rows |
| [`df_rolling_sum`](man/df_rolling_sum.md) | gives the sum of the last rows |
| [`df_round`](man/df_round.md) | rounds every decimal column |
| [`df_row_number`](man/df_row_number.md) | numbers the rows of each group from 1 |
| [`df_second`](man/df_second.md) | returns the second |
| [`df_select`](man/df_select.md) | keeps only the named columns, in your order |
| [`df_series`](man/df_series.md) | makes one named column of type `T` from a list of values |
| [`df_set`](man/df_set.md) | changes one row |
| [`df_set_failed`](man/df_set_failed.md) | marks a dataframe as failed with your message |
| [`df_set_null`](man/df_set_null.md) | makes one row null |
| [`df_set_threads`](man/df_set_threads.md) | sets how many threads CFrames may use |
| [`df_shrink`](man/df_shrink.md) | frees the memory that removed rows left behind |
| [`df_slice`](man/df_slice.md) | keeps `count` rows, starting at row `offset` |
| [`df_sort`](man/df_sort.md) | sorts rows by one column |
| [`df_sort_by`](man/df_sort_by.md) | sorts rows by several columns |
| [`df_str_lower`](man/df_str_lower.md) | makes every string lower case |
| [`df_str_trim`](man/df_str_trim.md) | removes spaces from both ends of every string |
| [`df_str_upper`](man/df_str_upper.md) | makes every string upper case |
| [`df_sum`](man/df_sum.md) | adds the values of each group |
| [`df_sum_int`](man/df_sum_int.md) | adds integers exactly |
| [`df_summarize`](man/df_summarize.md) | groups by one or more columns |
| [`df_tail`](man/df_tail.md) | keeps the last `n` rows |
| [`df_threads`](man/df_threads.md) | returns how many threads CFrames will use |
| [`df_top`](man/df_top.md) | keeps the rows with the smallest or largest values |
| [`DF_TYPES`](man/DF_TYPES.md) | sets the type of some columns |
| [`df_weekday`](man/df_weekday.md) | returns the day of the week |
| [`df_when`](man/df_when.md) | writes a condition on a number column |
| [`df_when_date`](man/df_when_date.md) | compares a date column with a date |
| [`df_when_datetime`](man/df_when_datetime.md) | compares a datetime column with a datetime |
| [`df_when_text`](man/df_when_text.md) | writes a condition on a string column |
| [`DF_WHERE`](man/DF_WHERE.md) | writes the list for the where option |
| [`df_window`](man/df_window.md) | adds a column computed from the other rows of a group |
| [`df_write_csv`](man/df_write_csv.md) | writes a dataframe to a CSV file |
| [`df_write_csv_opts`](man/df_write_csv_opts.md) | writes a CSV file in a chosen form |
| [`df_year`](man/df_year.md) | returns the year |
