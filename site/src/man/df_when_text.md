# df_when_text

## NAME

`df_when_text` - writes a condition on a string column

## SYNOPSIS

```c
#include "df.h"

df_cond df_when_text(const char *col, df_cmp cmp, const char *text)
```

## DESCRIPTION

`df_when_text` writes a condition on a string column.
It compares byte by byte, so capital letters matter.

| Argument | Meaning |
|---|---|
| `col` | The column name. |
| `cmp` | The comparison. |
| `text` | The text to compare with. |

## RETURN VALUE

A condition.

## ERRORS

This function does not report errors.

## EXAMPLES

```c
{{#include ../../examples/conditions-df_when_text.c}}
```

Output:

```text
{{#include ../../examples/conditions-df_when_text.out}}
```

## SEE ALSO

[`df_keep_where`](df_keep_where.md), [`df_when`](df_when.md), [`DF_WHERE`](DF_WHERE.md), [Conditions](../conditions.md)
