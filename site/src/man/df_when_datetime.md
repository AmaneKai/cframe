# df_when_datetime

## NAME

`df_when_datetime` - compares a datetime column with a datetime

## SYNOPSIS

```c
#include "df.h"

df_cond df_when_datetime(const char *col, df_cmp cmp, df_datetime value)
```

## DESCRIPTION

`df_when_datetime` compares a datetime column with a datetime.
Use it in `DF_WHERE`, `df_keep_where` and `df_keep_any`.
A null passes no condition.
Another column type needs another condition: `df_when` or `df_when_text`.

| Argument | Meaning |
|---|---|
| `col` | The column. |
| `cmp` | `DF_EQ`, `DF_NE`, `DF_LT`, `DF_LE`, `DF_GT` or `DF_GE`. |
| `value` | A `df_datetime`. |

## RETURN VALUE

A condition.

## ERRORS

A column of another type: `false` from the function that uses it. Then `df_error` gives the message.

## EXAMPLES

```c
{{#include ../../examples/conditions-df_when_datetime.c}}
```

Output:

```text
{{#include ../../examples/conditions-df_when_datetime.out}}
```

## SEE ALSO

[Conditions](../conditions.md)
