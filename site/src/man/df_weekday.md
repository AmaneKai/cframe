# df_weekday

## NAME

`df_weekday` - returns the day of the week

## SYNOPSIS

```c
#include "df.h"

int df_weekday(x)
```

## DESCRIPTION

`df_weekday` returns the day of the week, from 0 (Monday) to 6 (Sunday).
It takes a `df_date` or a `df_datetime`.
Use it on one element: `df_weekday(col[i])`.

| Argument | Meaning |
|---|---|
| `x` | A `df_date` or a `df_datetime`. |

## RETURN VALUE

The day of the week, from 0 (Monday) to 6 (Sunday).

## ERRORS

This function does not report errors. Then `df_error` gives the message.

## EXAMPLES

```c
{{#include ../../examples/dates-df_weekday.c}}
```

Output:

```text
{{#include ../../examples/dates-df_weekday.out}}
```

## SEE ALSO

[Dates](../dates.md)
