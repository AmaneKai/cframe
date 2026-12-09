# df_round

## NAME

`df_round` - rounds every decimal column

## SYNOPSIS

```c
#include "df.h"

bool df_round(df_t *df, int decimals)
```

## DESCRIPTION

`df_round` rounds every `float` and `double` column.
Halves go away from zero.
A negative value that rounds to zero stays negative zero.
Other columns do not change.

| Argument | Meaning |
|---|---|
| `df` | The dataframe. |
| `decimals` | From 0 to 15. |

## RETURN VALUE

`true`.

## ERRORS

The number is out of range: `false`. Then `df_error` gives the message.

## EXAMPLES

```c
{{#include ../../examples/change-df_round.c}}
```

Output:

```text
{{#include ../../examples/change-df_round.out}}
```

## SEE ALSO

[Change values](../change.md)
