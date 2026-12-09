# df_fill_null_from

## NAME

`df_fill_null_from` - fills nulls with the values of another column

## SYNOPSIS

```c
#include "df.h"

bool df_fill_null_from(df_t *df, const char *target, const char *source)
```

## DESCRIPTION

`df_fill_null_from` fills nulls with the values of another column.
It uses the value in the same row.
The types must be equal, or the target a float column.

| Argument | Meaning |
|---|---|
| `df` | The dataframe. |
| `target` | The column with nulls. |
| `source` | The column to take values from. |

## RETURN VALUE

`true`.

## ERRORS

A column is missing or the types differ: `false`. Then `df_error` gives the message.

## EXAMPLES

```c
{{#include ../../examples/change-df_fill_null_from.c}}
```

Output:

```text
{{#include ../../examples/change-df_fill_null_from.out}}
```

## SEE ALSO

[Change values](../change.md)
