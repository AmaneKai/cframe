# df_second

## NAME

`df_second` - returns the second

## SYNOPSIS

```c
#include "df.h"

int df_second(df_datetime t)
```

## DESCRIPTION

`df_second` returns the second, from 0 to 59.
It takes a `df_datetime`. A `df_date` has no time of day.

| Argument | Meaning |
|---|---|
| `t` | A `df_datetime`. |

## RETURN VALUE

The second, from 0 to 59.

## ERRORS

This function does not report errors. Then `df_error` gives the message.

## EXAMPLES

```c
{{#include ../../examples/dates-df_second.c}}
```

Output:

```text
{{#include ../../examples/dates-df_second.out}}
```

## SEE ALSO

[Dates](../dates.md)
