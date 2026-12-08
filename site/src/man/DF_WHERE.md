# DF_WHERE

## NAME

`DF_WHERE` - writes the list for the where option

## SYNOPSIS

```c
#include "df.h"

DF_WHERE(condition, ...)
```

## DESCRIPTION

`DF_WHERE` writes the list for the `where` option of a reader.
The reader then keeps only rows that pass.
Rows that fail do not stay in memory.
The condition columns must be loaded columns.
Set `types` for every loaded column to make a CSV read faster.

| Argument | Meaning |
|---|---|
| `...` | One or more conditions. |

## RETURN VALUE

A list of conditions.

## ERRORS

This function does not report errors.

## EXAMPLES

```c
{{#include ../../examples/conditions-DF_WHERE.c}}
```

Output:

```text
{{#include ../../examples/conditions-DF_WHERE.out}}
```

## SEE ALSO

[`df_keep_where`](df_keep_where.md), [`df_when`](df_when.md), [`df_when_text`](df_when_text.md), [Conditions](../conditions.md)
