# df_keep_where

## NAME

`df_keep_where` - keeps the rows that pass conditions

## SYNOPSIS

```c
#include "df.h"

bool df_keep_where(df_t *df, condition, ...)
```

## DESCRIPTION

`df_keep_where` keeps the rows that pass every condition.
Write conditions with `df_when` and `df_when_text`.
A null passes no condition. A NaN value passes no condition.

| Argument | Meaning |
|---|---|
| `df` | The dataframe. |
| `...` | One or more conditions. |

## RETURN VALUE

`true`.

## ERRORS

A column is missing or has the other kind of type: `false`. Then `df_error` gives the message.

## EXAMPLES

```c
{{#include ../../examples/conditions-df_keep_where.c}}
```

Output:

```text
{{#include ../../examples/conditions-df_keep_where.out}}
```

## SEE ALSO

[`df_keep_any`](df_keep_any.md), [`df_when`](df_when.md), [`df_when_text`](df_when_text.md), [`DF_WHERE`](DF_WHERE.md), [Conditions](../conditions.md)
