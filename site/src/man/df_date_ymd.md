# df_date_ymd

## NAME

`df_date_ymd` - builds a date from a year, a month and a day

## SYNOPSIS

```c
#include "df.h"

df_date df_date_ymd(int year, int month, int day)
```

## DESCRIPTION

`df_date_ymd` builds a date from a year, a month and a day.
It does not check the day.

| Argument | Meaning |
|---|---|
| `year` | The year. |
| `month` | From 1 to 12. |
| `day` | From 1 to 31. |

## RETURN VALUE

A `df_date`.

## ERRORS

This function does not report errors. Then `df_error` gives the message.

## CAVEATS

A day that does not exist moves to the next month. `df_date_ymd(2021, 2, 30)` is 2021-03-02.

## EXAMPLES

```c
{{#include ../../examples/dates-df_date_ymd.c}}
```

Output:

```text
{{#include ../../examples/dates-df_date_ymd.out}}
```

## SEE ALSO

[Dates](../dates.md)
