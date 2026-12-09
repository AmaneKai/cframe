# df_datetime_from_unix

## NAME

`df_datetime_from_unix` - turns Unix seconds into a datetime

## SYNOPSIS

```c
#include "df.h"

df_datetime df_datetime_from_unix(int64_t secs)
```

## DESCRIPTION

`df_datetime_from_unix` turns Unix seconds into a datetime.
Use it with `df_derive` to turn a column of Unix times into datetimes.

| Argument | Meaning |
|---|---|
| `secs` | Seconds since 1970-01-01. |

## RETURN VALUE

A `df_datetime`.

## ERRORS

This function does not report errors. Then `df_error` gives the message.

## EXAMPLES

```c
{{#include ../../examples/dates-df_datetime_from_unix.c}}
```

Output:

```text
{{#include ../../examples/dates-df_datetime_from_unix.out}}
```

## SEE ALSO

[Dates](../dates.md)
