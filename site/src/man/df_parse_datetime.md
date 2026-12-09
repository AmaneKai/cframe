# df_parse_datetime

## NAME

`df_parse_datetime` - turns text into a datetime

## SYNOPSIS

```c
#include "df.h"

bool df_parse_datetime(const char *s, df_datetime *out)
```

## DESCRIPTION

`df_parse_datetime` turns text into a datetime.
It accepts `YYYY-MM-DD`, with an optional time, up to 6 decimals of a second and a zone.
A zone becomes UTC.
Text with no time is midnight.

| Argument | Meaning |
|---|---|
| `s` | The text. |
| `out` | Where the datetime goes. It can be `NULL`. |

## RETURN VALUE

`true`.

## ERRORS

The text is not a datetime: `false`, and nothing is written. It sets no message for `df_error`. Then `df_error` gives the message.

## EXAMPLES

```c
{{#include ../../examples/dates-df_parse_datetime.c}}
```

Output:

```text
{{#include ../../examples/dates-df_parse_datetime.out}}
```

## SEE ALSO

[Dates](../dates.md)
