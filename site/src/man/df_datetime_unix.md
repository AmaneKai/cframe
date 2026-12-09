# df_datetime_unix

## NAME

`df_datetime_unix` - turns a datetime into Unix seconds

## SYNOPSIS

```c
#include "df.h"

int64_t df_datetime_unix(df_datetime t)
```

## DESCRIPTION

`df_datetime_unix` turns a datetime into Unix seconds.
It rounds down: the microseconds are dropped.

| Argument | Meaning |
|---|---|
| `t` | The datetime. |

## RETURN VALUE

Seconds since 1970-01-01.

## ERRORS

This function does not report errors. Then `df_error` gives the message.

## EXAMPLES

```c
{{#include ../../examples/dates-df_datetime_unix.c}}
```

Output:

```text
{{#include ../../examples/dates-df_datetime_unix.out}}
```

## SEE ALSO

[Dates](../dates.md)
