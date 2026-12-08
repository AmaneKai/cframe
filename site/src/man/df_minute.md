# df_minute

## NAME

`df_minute` - returns the minute

## SYNOPSIS

```c
#include "df.h"

int df_minute(int64_t seconds)
```

## DESCRIPTION

`df_minute` returns the minute.

| Argument | Meaning |
|---|---|
| `seconds` | Seconds since 1970. |

## RETURN VALUE

0 to 59.

## ERRORS

This function does not report errors.

## EXAMPLES

```c
{{#include ../../examples/dates-df_minute.c}}
```

Output:

```text
{{#include ../../examples/dates-df_minute.out}}
```

## SEE ALSO

[`df_parse_time`](df_parse_time.md), [`df_mark_date`](df_mark_date.md), [`df_mark_datetime`](df_mark_datetime.md), [`df_year`](df_year.md), [`df_month`](df_month.md), [`df_day`](df_day.md), [`df_hour`](df_hour.md), [`df_second`](df_second.md), [`df_weekday`](df_weekday.md), [Dates](../dates.md)
