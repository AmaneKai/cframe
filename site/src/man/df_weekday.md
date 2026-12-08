# df_weekday

## NAME

`df_weekday` - returns the day of the week

## SYNOPSIS

```c
#include "df.h"

int df_weekday(int64_t seconds)
```

## DESCRIPTION

`df_weekday` returns the day of the week. Monday is 0.

| Argument | Meaning |
|---|---|
| `seconds` | Seconds since 1970. |

## RETURN VALUE

0 for Monday to 6 for Sunday.

## ERRORS

This function does not report errors.

## EXAMPLES

```c
{{#include ../../examples/dates-df_weekday.c}}
```

Output:

```text
{{#include ../../examples/dates-df_weekday.out}}
```

## SEE ALSO

[`df_parse_time`](df_parse_time.md), [`df_mark_date`](df_mark_date.md), [`df_mark_datetime`](df_mark_datetime.md), [`df_year`](df_year.md), [`df_month`](df_month.md), [`df_day`](df_day.md), [`df_hour`](df_hour.md), [`df_minute`](df_minute.md), [`df_second`](df_second.md), [Dates](../dates.md)
