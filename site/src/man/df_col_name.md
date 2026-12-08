# df_col_name

## NAME

`df_col_name` - returns the name of a column

## SYNOPSIS

```c
#include "df.h"

char *df_col_name(col)
```

## DESCRIPTION

`df_col_name` returns the name of a column.
It returns `NULL` for a column without a name.

| Argument | Meaning |
|---|---|
| `col` | A column. |

## RETURN VALUE

The name, or `NULL`.

## ERRORS

This function does not report errors.

## EXAMPLES

```c
{{#include ../../examples/read-column-df_col_name.c}}
```

Output:

```text
{{#include ../../examples/read-column-df_col_name.out}}
```

## SEE ALSO

[`df_col`](df_col.md), [`df_col_at`](df_col_at.md), [`df_nrows`](df_nrows.md), [`df_len`](df_len.md), [`df_cap`](df_cap.md), [`df_null_count`](df_null_count.md), [`df_is_null`](df_is_null.md), [`df_print`](df_print.md), [Read a column](../read-column.md)
