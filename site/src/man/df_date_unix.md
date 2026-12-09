# df_date_unix

## NAME

`df_date_unix` - turns a date into Unix seconds

## SYNOPSIS

```c
#include "df.h"

int64_t df_date_unix(df_date d)
```

## DESCRIPTION

`df_date_unix` turns a date into Unix seconds.
The time is midnight UTC.

| Argument | Meaning |
|---|---|
| `d` | The date. |

## RETURN VALUE

Seconds since 1970-01-01.

## ERRORS

This function does not report errors. Then `df_error` gives the message.

## EXAMPLES

```c
{{#include ../../examples/dates-df_date_unix.c}}
```

Output:

```text
{{#include ../../examples/dates-df_date_unix.out}}
```

## SEE ALSO

[Dates](../dates.md)
