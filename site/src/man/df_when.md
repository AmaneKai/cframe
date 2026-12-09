# df_when

## NAME

`df_when` - writes a condition on a number column

## SYNOPSIS

```c
#include "df.h"

df_cond df_when(const char *col, df_cmp cmp, double value)
```

## DESCRIPTION

`df_when` writes a condition on a number column.
`cmp` is `DF_EQ`, `DF_NE`, `DF_LT`, `DF_LE`, `DF_GT` or `DF_GE`.
A date or datetime column needs `df_when_date` or `df_when_datetime`.

| Argument | Meaning |
|---|---|
| `col` | The column name. |
| `cmp` | The comparison. |
| `value` | The number to compare with. |

## RETURN VALUE

A condition.

## ERRORS

This function does not report errors.

## EXAMPLES

```c
{{#include ../../examples/conditions-df_when.c}}
```

Output:

```text
{{#include ../../examples/conditions-df_when.out}}
```

## SEE ALSO

[`df_keep_where`](df_keep_where.md), [`df_when_text`](df_when_text.md), [`DF_WHERE`](DF_WHERE.md), [Conditions](../conditions.md)
