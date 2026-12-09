# df_hour

## NAME

`df_hour` - returns the hour

## SYNOPSIS

```c
#include "df.h"

int df_hour(df_datetime t)
```

## DESCRIPTION

`df_hour` returns the hour, from 0 to 23.
It takes a `df_datetime`. A `df_date` has no time of day.

| Argument | Meaning |
|---|---|
| `t` | A `df_datetime`. |

## RETURN VALUE

The hour, from 0 to 23.

## ERRORS

This function does not report errors. Then `df_error` gives the message.

## EXAMPLES

```c
{{#include ../../examples/dates-df_hour.c}}
```

Output:

```text
{{#include ../../examples/dates-df_hour.out}}
```

## SEE ALSO

[Dates](../dates.md)
