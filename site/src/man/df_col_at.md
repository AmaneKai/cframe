# df_col_at

## NAME

`df_col_at` - returns the column at a position

## SYNOPSIS

```c
#include "df.h"

T *df_col_at(const df_t *df, size_t idx, T)
```

## DESCRIPTION

`df_col_at` returns the column at a position. The first position is 0.

| Argument | Meaning |
|---|---|
| `df` | The dataframe. |
| `idx` | The position, from 0. |
| `T` | The element type. |

## RETURN VALUE

A pointer to the column.

## ERRORS

The position is too large, or another type: `NULL`. Then `df_error` gives the message.

## EXAMPLES

```c
{{#include ../../examples/read-column-df_col_at.c}}
```

Output:

```text
{{#include ../../examples/read-column-df_col_at.out}}
```

## SEE ALSO

[`df_col`](df_col.md), [`df_nrows`](df_nrows.md), [`df_len`](df_len.md), [`df_cap`](df_cap.md), [`df_null_count`](df_null_count.md), [`df_col_name`](df_col_name.md), [`df_is_null`](df_is_null.md), [`df_print`](df_print.md), [Read a column](../read-column.md)
