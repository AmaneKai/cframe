# df_keep_any

## NAME

`df_keep_any` - keeps the rows that pass at least one condition

## SYNOPSIS

```c
#include "df.h"

bool df_keep_any(df_t *df, df_cond condition, ...)
```

## DESCRIPTION

`df_keep_any` keeps the rows that pass at least one condition.
It means "or". `df_keep_where` means "and".
You write no column types.

To get "(A or B) and C", call `df_keep_any`, then `df_keep_where`.

| Argument | Meaning |
|---|---|
| `df` | The dataframe. It changes. |
| `condition` | One or more of `df_when` and `df_when_text`. |

## RETURN VALUE

`true`.

## ERRORS

A column is missing, or the condition has the wrong type: `false`. Then `df_error` gives the message.

## CAVEATS

A null passes no condition.
A condition compares a column with a fixed value, not with another column.
For that, use `df_filter`.

## EXAMPLES

```c
{{#include ../../examples/conditions-df_keep_any.c}}
```

Output:

```text
{{#include ../../examples/conditions-df_keep_any.out}}
```

## SEE ALSO

[Conditions](../conditions.md)
