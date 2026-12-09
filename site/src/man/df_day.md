# df_day

## NAME

`df_day` - returns the day of the month

## SYNOPSIS

```c
#include "df.h"

int df_day(x)
```

## DESCRIPTION

`df_day` returns the day of the month.
It takes a `df_date` or a `df_datetime`.
Use it on one element: `df_day(col[i])`.

| Argument | Meaning |
|---|---|
| `x` | A `df_date` or a `df_datetime`. |

## RETURN VALUE

The day of the month.

## ERRORS

This function does not report errors. Then `df_error` gives the message.

## EXAMPLES

```c
{{#include ../../examples/dates-df_day.c}}
```

Output:

```text
{{#include ../../examples/dates-df_day.out}}
```

## SEE ALSO

[Dates](../dates.md)
