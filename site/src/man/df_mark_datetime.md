# df_mark_datetime

## NAME

`df_mark_datetime` - shows an `int64_t` column as dates with times

## SYNOPSIS

```c
#include "df.h"

bool df_mark_datetime(void *col)
```

## DESCRIPTION

`df_mark_datetime` shows an `int64_t` column as dates with times.

| Argument | Meaning |
|---|---|
| `col` | An `int64_t` column. |

## RETURN VALUE

`true`.

## ERRORS

Another type: `false`. Then `df_error` gives the message.

## EXAMPLES

```c
{{#include ../../examples/dates-df_mark_datetime.c}}
```

Output:

```text
{{#include ../../examples/dates-df_mark_datetime.out}}
```

## SEE ALSO

[`df_parse_time`](df_parse_time.md), [`df_mark_date`](df_mark_date.md), [`df_year`](df_year.md), [`df_month`](df_month.md), [`df_day`](df_day.md), [`df_hour`](df_hour.md), [`df_minute`](df_minute.md), [`df_second`](df_second.md), [`df_weekday`](df_weekday.md), [Dates](../dates.md)
