# Conditions

A condition is a filter written as data.
A reader uses it while it reads a file, so rows that fail never stay in memory.
For a table that is already loaded, use [`df_filter`](man/df_filter.md).

| Name | What it does |
|---|---|
| [`df_when`](man/df_when.md) | writes a condition on a number column |
| [`df_when_text`](man/df_when_text.md) | writes a condition on a string column |
| [`DF_WHERE`](man/DF_WHERE.md) | writes the list for the where option |
| [`df_when_date`](man/df_when_date.md) | compares a date column with a date |
| [`df_when_datetime`](man/df_when_datetime.md) | compares a datetime column with a datetime |
