# df_len

## NAME

`df_len` - returns the number of values in a column

## SYNOPSIS

```c
#include "df.h"

size_t df_len(col)
```

## DESCRIPTION

`df_len` returns the number of values in a column.

| Argument | Meaning |
|---|---|
| `col` | A column. |

## RETURN VALUE

The number of values. 0 for `NULL`.

## ERRORS

This function does not report errors.

## EXAMPLES

```c
{{#include ../../examples/read-column-df_len.c}}
```

Output:

```text
{{#include ../../examples/read-column-df_len.out}}
```

## SEE ALSO

[`df_col`](df_col.md), [`df_col_at`](df_col_at.md), [`df_nrows`](df_nrows.md), [`df_cap`](df_cap.md), [`df_null_count`](df_null_count.md), [`df_col_name`](df_col_name.md), [`df_is_null`](df_is_null.md), [`df_print`](df_print.md), [Read a column](../read-column.md)
