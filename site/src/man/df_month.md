# df_month

## NAME

`df_month` - returns the month

## SYNOPSIS

```c
#include "df.h"

int df_month(x)
```

## DESCRIPTION

`df_month` returns the month, from 1 to 12.
It takes a `df_date` or a `df_datetime`.
Use it on one element: `df_month(col[i])`.

| Argument | Meaning |
|---|---|
| `x` | A `df_date` or a `df_datetime`. |

## RETURN VALUE

The month, from 1 to 12.

## ERRORS

This function does not report errors. Then `df_error` gives the message.

## EXAMPLES

```c
{{#include ../../examples/dates-df_month.c}}
```

Output:

```text
{{#include ../../examples/dates-df_month.out}}
```

## SEE ALSO

[Dates](../dates.md)
