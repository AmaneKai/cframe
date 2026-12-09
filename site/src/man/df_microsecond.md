# df_microsecond

## NAME

`df_microsecond` - returns the microseconds after the second

## SYNOPSIS

```c
#include "df.h"

int df_microsecond(df_datetime t)
```

## DESCRIPTION

`df_microsecond` returns the microseconds after the second, from 0 to 999999.
It takes a `df_datetime`. A `df_date` has no time of day.

| Argument | Meaning |
|---|---|
| `t` | A `df_datetime`. |

## RETURN VALUE

The microseconds after the second, from 0 to 999999.

## ERRORS

This function does not report errors. Then `df_error` gives the message.

## EXAMPLES

```c
{{#include ../../examples/dates-df_microsecond.c}}
```

Output:

```text
{{#include ../../examples/dates-df_microsecond.out}}
```

## SEE ALSO

[Dates](../dates.md)
