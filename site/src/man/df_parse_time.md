# df_parse_time

## NAME

`df_parse_time` - turns text into seconds

## SYNOPSIS

```c
#include "df.h"

bool df_parse_time(const char *s, int64_t *out)
```

## DESCRIPTION

`df_parse_time` turns text into seconds.
It accepts `YYYY-MM-DD`, with an optional time and zone. A zone becomes UTC.
It returns `false` for other text.

| Argument | Meaning |
|---|---|
| `s` | The text. |
| `out` | Where the seconds go. |

## RETURN VALUE

`true`.

## ERRORS

The text has another form: `false`. It does not set a message for `df_error`.

## EXAMPLES

```c
{{#include ../../examples/dates-df_parse_time.c}}
```

Output:

```text
{{#include ../../examples/dates-df_parse_time.out}}
```

## SEE ALSO

[`df_mark_date`](df_mark_date.md), [`df_mark_datetime`](df_mark_datetime.md), [`df_year`](df_year.md), [`df_month`](df_month.md), [`df_day`](df_day.md), [`df_hour`](df_hour.md), [`df_minute`](df_minute.md), [`df_second`](df_second.md), [`df_weekday`](df_weekday.md), [Dates](../dates.md)
