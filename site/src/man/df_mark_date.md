# df_mark_date

## NAME

`df_mark_date` - shows an `int64_t` column as dates

## SYNOPSIS

```c
#include "df.h"

bool df_mark_date(void *col)
```

## DESCRIPTION

`df_mark_date` shows an `int64_t` column as dates.

| Argument | Meaning |
|---|---|
| `col` | An `int64_t` column. |

## RETURN VALUE

`true`.

## ERRORS

Another type: `false`. Then `df_error` gives the message.

## EXAMPLES

```c
{{#include ../../examples/dates-df_mark_date.c}}
```

Output:

```text
{{#include ../../examples/dates-df_mark_date.out}}
```

## SEE ALSO

[`df_parse_time`](df_parse_time.md), [`df_mark_datetime`](df_mark_datetime.md), [`df_year`](df_year.md), [`df_month`](df_month.md), [`df_day`](df_day.md), [`df_hour`](df_hour.md), [`df_minute`](df_minute.md), [`df_second`](df_second.md), [`df_weekday`](df_weekday.md), [Dates](../dates.md)
