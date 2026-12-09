# df_datetime_ymd_hms

## NAME

`df_datetime_ymd_hms` - builds a datetime from a date and a time

## SYNOPSIS

```c
#include "df.h"

df_datetime df_datetime_ymd_hms(int year, int month, int day, int hour, int minute, int second)
```

## DESCRIPTION

`df_datetime_ymd_hms` builds a datetime from a date and a time.
It does not check its arguments.
The microseconds are 0.

| Argument | Meaning |
|---|---|
| `year` | The year. |
| `month` | From 1 to 12. |
| `day` | From 1 to 31. |
| `hour` | From 0 to 23. |
| `minute` | From 0 to 59. |
| `second` | From 0 to 59. |

## RETURN VALUE

A `df_datetime`.

## ERRORS

This function does not report errors. Then `df_error` gives the message.

## EXAMPLES

```c
{{#include ../../examples/dates-df_datetime_ymd_hms.c}}
```

Output:

```text
{{#include ../../examples/dates-df_datetime_ymd_hms.out}}
```

## SEE ALSO

[Dates](../dates.md)
