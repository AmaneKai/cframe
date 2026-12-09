# df_date_from_unix

## NAME

`df_date_from_unix` - turns Unix seconds into a date

## SYNOPSIS

```c
#include "df.h"

df_date df_date_from_unix(int64_t secs)
```

## DESCRIPTION

`df_date_from_unix` turns Unix seconds into a date.
It rounds down to the day, in UTC.

| Argument | Meaning |
|---|---|
| `secs` | Seconds since 1970-01-01. |

## RETURN VALUE

A `df_date`.

## ERRORS

This function does not report errors. Then `df_error` gives the message.

## EXAMPLES

```c
{{#include ../../examples/dates-df_date_from_unix.c}}
```

Output:

```text
{{#include ../../examples/dates-df_date_from_unix.out}}
```

## SEE ALSO

[Dates](../dates.md)
