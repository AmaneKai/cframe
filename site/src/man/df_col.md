# df_col

## NAME

`df_col` - returns a column as a typed array

## SYNOPSIS

```c
#include "df.h"

T *df_col(const df_t *df, const char *name, T)
```

## DESCRIPTION

`df_col` returns a column as a typed array. The dataframe still owns it.
It returns `NULL` if the column is missing or has another type.

| Argument | Meaning |
|---|---|
| `df` | The dataframe. |
| `name` | The column name. |
| `T` | The element type. |

## RETURN VALUE

A pointer to the column. Do not free it.

## ERRORS

No such column, or another type: `NULL`. Then `df_error` gives the message.

## CAVEATS

Always check the result.

## EXAMPLES

```c
{{#include ../../examples/read-column-df_col.c}}
```

Output:

```text
{{#include ../../examples/read-column-df_col.out}}
```

## SEE ALSO

[`df_col_at`](df_col_at.md), [`df_nrows`](df_nrows.md), [`df_len`](df_len.md), [`df_cap`](df_cap.md), [`df_null_count`](df_null_count.md), [`df_col_name`](df_col_name.md), [`df_is_null`](df_is_null.md), [`df_print`](df_print.md), [Read a column](../read-column.md)
