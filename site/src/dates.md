# Dates

CFrames has two date types. Neither has a time zone.

| Type | Holds | Size |
|---|---|---|
| `df_date` | a day, as days since 1970-01-01 | 4 bytes |
| `df_datetime` | a day and time, as microseconds since 1970-01-01 | 8 bytes |

Both are small structs, so C can tell them from plain integers.
A column is read with the type: `df_col(df, "day", df_date)`.
`df_col_type` gives `DF_T_DATE` or `DF_T_DATETIME`.

CFrames never guesses that a column is a date. Ask for it in the CSV `types`.
Parquet dates and timestamps are read as dates and datetimes.
A Parquet timestamp in milliseconds or nanoseconds is converted to microseconds.

## Make, show and compare

- Build one with `df_date_ymd` or `df_datetime_ymd_hms`.
- Read one from text with `df_parse_date` or `df_parse_datetime`.
- Filter with `df_when_date` and `df_when_datetime`. A plain number is refused.
- A datetime prints its fraction of a second only if it has one: `10:30:00.5`.
- A null date is made with `df_push_null`. `DF_NULL` does not fit in a struct.

## Unix seconds

A column of Unix seconds is a plain `int64_t` column. Turn it into datetimes with `df_derive`.

```c
{{#include ../examples/dates-Unix-seconds.c}}
```

Output:

```text
{{#include ../examples/dates-Unix-seconds.out}}
```

## Limits

- The earliest and latest date are about 5.8 million years from 1970.
- The earliest and latest datetime are about 292,000 years from 1970.
- A CSV read keeps up to 6 decimals of a second.
  More decimals are an error, unless the read option `drop_fraction` is set.
- The sum and mean of dates are refused. The smallest and largest are dates.

| Name | What it does |
|---|---|
| [`df_date_ymd`](man/df_date_ymd.md) | builds a date |
| [`df_datetime_ymd_hms`](man/df_datetime_ymd_hms.md) | builds a datetime |
| [`df_parse_date`](man/df_parse_date.md) | turns text into a date |
| [`df_parse_datetime`](man/df_parse_datetime.md) | turns text into a datetime |
| [`df_date_from_unix`](man/df_date_from_unix.md) | turns Unix seconds into a date |
| [`df_date_unix`](man/df_date_unix.md) | turns a date into Unix seconds |
| [`df_datetime_from_unix`](man/df_datetime_from_unix.md) | turns Unix seconds into a datetime |
| [`df_datetime_unix`](man/df_datetime_unix.md) | turns a datetime into Unix seconds |
| [`df_year`](man/df_year.md) | returns the year |
| [`df_month`](man/df_month.md) | returns the month, from 1 to 12 |
| [`df_day`](man/df_day.md) | returns the day of the month |
| [`df_weekday`](man/df_weekday.md) | returns the day of the week |
| [`df_hour`](man/df_hour.md) | returns the hour |
| [`df_minute`](man/df_minute.md) | returns the minute |
| [`df_second`](man/df_second.md) | returns the second |
| [`df_microsecond`](man/df_microsecond.md) | returns the microseconds after the second |
