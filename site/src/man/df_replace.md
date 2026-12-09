# df_replace

## NAME

`df_replace` - puts a new column in the place of an old one

## SYNOPSIS

```c
#include "df.h"

bool df_replace(df_t *df, const char *name, col)
```

## DESCRIPTION

`df_replace` puts a new column in the place of an old one.
The position stays. The type can change.
The dataframe then owns the new column.

| Argument | Meaning |
|---|---|
| `df` | The dataframe. |
| `name` | The column to replace. |
| `col` | A column of the same length. |

## RETURN VALUE

`true`.

## ERRORS

No such column, or the length differs: `false`. Then `df_error` gives the message.

## EXAMPLES

```c
{{#include ../../examples/columns-df_replace.c}}
```

Output:

```text
{{#include ../../examples/columns-df_replace.out}}
```

## SEE ALSO

[Columns](../columns.md)
