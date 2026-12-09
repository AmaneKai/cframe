# df_require_col

## NAME

`df_require_col` - returns a column, or marks the dataframe as failed

## SYNOPSIS

```c
#include "df.h"

T *df_require_col(df_t *df, const char *name, T)
```

## DESCRIPTION

`df_require_col` returns a column, like `df_col`.
A missing column or a wrong type also marks the dataframe as failed.
A derive on a failed dataframe does nothing.
So fetch all your columns, derive, then check `df_ok` once.

| Argument | Meaning |
|---|---|
| `df` | The dataframe. |
| `name` | The column. |
| `T` | The element type. |

## RETURN VALUE

The column.

## ERRORS

No such column, or another type: `NULL`. Then `df_error` gives the message.

## EXAMPLES

```c
{{#include ../../examples/read-column-df_require_col.c}}
```

Output:

```text
{{#include ../../examples/read-column-df_require_col.out}}
```

## SEE ALSO

[Read a column](../read-column.md)
