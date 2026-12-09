# df_minute

## NAME

`df_minute` - returns the minute

## SYNOPSIS

```c
#include "df.h"

int df_minute(df_datetime t)
```

## DESCRIPTION

`df_minute` returns the minute, from 0 to 59.
It takes a `df_datetime`. A `df_date` has no time of day.

| Argument | Meaning |
|---|---|
| `t` | A `df_datetime`. |

## RETURN VALUE

The minute, from 0 to 59.

## ERRORS

This function does not report errors. Then `df_error` gives the message.

## EXAMPLES

```c
{{#include ../../examples/dates-df_minute.c}}
```

Output:

```text
{{#include ../../examples/dates-df_minute.out}}
```

## SEE ALSO

[Dates](../dates.md)
