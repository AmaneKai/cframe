# df_year

## NAME

`df_year` - returns the year

## SYNOPSIS

```c
#include "df.h"

int df_year(x)
```

## DESCRIPTION

`df_year` returns the year.
It takes a `df_date` or a `df_datetime`.
Use it on one element: `df_year(col[i])`.

| Argument | Meaning |
|---|---|
| `x` | A `df_date` or a `df_datetime`. |

## RETURN VALUE

The year.

## ERRORS

This function does not report errors. Then `df_error` gives the message.

## EXAMPLES

```c
{{#include ../../examples/dates-df_year.c}}
```

Output:

```text
{{#include ../../examples/dates-df_year.out}}
```

## SEE ALSO

[Dates](../dates.md)
