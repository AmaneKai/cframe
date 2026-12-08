# df_month

## NAME

`df_month` - returns the month, from 1 to 12

## SYNOPSIS

```c
#include "df.h"

int df_month(int64_t seconds)
```

## DESCRIPTION

`df_month` returns the month, from 1 to 12.

| Argument | Meaning |
|---|---|
| `seconds` | Seconds since 1970. |

## RETURN VALUE

1 to 12.

## ERRORS

This function does not report errors.

## EXAMPLES

```c
{{#include ../../examples/dates-df_month.c}}
```

Output:

```text
{{#include ../../examples/dates-df_month.out}}
```

## SEE ALSO

[`df_parse_time`](df_parse_time.md), [`df_mark_date`](df_mark_date.md), [`df_mark_datetime`](df_mark_datetime.md), [`df_year`](df_year.md), [`df_day`](df_day.md), [`df_hour`](df_hour.md), [`df_minute`](df_minute.md), [`df_second`](df_second.md), [`df_weekday`](df_weekday.md), [Dates](../dates.md)
