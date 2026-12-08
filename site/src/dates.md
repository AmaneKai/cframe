# Dates

A date column is an `int64_t` column of seconds since 1970. It has no time zone.
CFrames never guesses that a column is a date. Ask for it in the CSV `types`.

| Name | What it does |
|---|---|
| [`df_parse_time`](man/df_parse_time.md) | turns text into seconds |
| [`df_mark_date`](man/df_mark_date.md) | shows an `int64_t` column as dates |
| [`df_mark_datetime`](man/df_mark_datetime.md) | shows an `int64_t` column as dates with times |
| [`df_year`](man/df_year.md) | returns the year |
| [`df_month`](man/df_month.md) | returns the month, from 1 to 12 |
| [`df_day`](man/df_day.md) | returns the day of the month |
| [`df_hour`](man/df_hour.md) | returns the hour, from 0 to 23 |
| [`df_minute`](man/df_minute.md) | returns the minute |
| [`df_second`](man/df_second.md) | returns the second |
| [`df_weekday`](man/df_weekday.md) | returns the day of the week |
