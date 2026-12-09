# df_parse_date

## NAME

`df_parse_date` - turns text into a date

## SYNOPSIS

```c
#include "df.h"

bool df_parse_date(const char *s, df_date *out)
```

## DESCRIPTION

`df_parse_date` turns text into a date.
It accepts `YYYY-MM-DD`, also with a time of `00:00:00`.
A time of day that is not midnight is refused.

| Argument | Meaning |
|---|---|
| `s` | The text. |
| `out` | Where the date goes. It can be `NULL`. |

## RETURN VALUE

`true`.

## ERRORS

The text is not a date: `false`, and nothing is written. It sets no message for `df_error`. Then `df_error` gives the message.

## EXAMPLES

```c
{{#include ../../examples/dates-df_parse_date.c}}
```

Output:

```text
{{#include ../../examples/dates-df_parse_date.out}}
```

## SEE ALSO

[Dates](../dates.md)
