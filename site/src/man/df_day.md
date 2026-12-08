# df_day

## NAME

`df_day` - returns the day of the month

## SYNOPSIS

```c
#include "df.h"

int df_day(int64_t seconds)
```

## DESCRIPTION

`df_day` returns the day of the month.

| Argument | Meaning |
|---|---|
| `seconds` | Seconds since 1970. |

## RETURN VALUE

1 to 31.

## ERRORS

This function does not report errors.

## EXAMPLES

```c
{{#include ../../examples/dates-df_day.c}}
```

Output:

```text
{{#include ../../examples/dates-df_day.out}}
```

## SEE ALSO

[`df_parse_time`](df_parse_time.md), [`df_mark_date`](df_mark_date.md), [`df_mark_datetime`](df_mark_datetime.md), [`df_year`](df_year.md), [`df_month`](df_month.md), [`df_hour`](df_hour.md), [`df_minute`](df_minute.md), [`df_second`](df_second.md), [`df_weekday`](df_weekday.md), [Dates](../dates.md)
