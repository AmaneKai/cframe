# df_null_count

## NAME

`df_null_count` - returns the number of nulls in a column

## SYNOPSIS

```c
#include "df.h"

size_t df_null_count(col)
```

## DESCRIPTION

`df_null_count` returns the number of nulls in a column.

| Argument | Meaning |
|---|---|
| `col` | A column. |

## RETURN VALUE

The number of nulls.

## ERRORS

This function does not report errors.

## EXAMPLES

```c
{{#include ../../examples/read-column-df_null_count.c}}
```

Output:

```text
{{#include ../../examples/read-column-df_null_count.out}}
```

## SEE ALSO

[`df_col`](df_col.md), [`df_col_at`](df_col_at.md), [`df_nrows`](df_nrows.md), [`df_len`](df_len.md), [`df_cap`](df_cap.md), [`df_col_name`](df_col_name.md), [`df_is_null`](df_is_null.md), [`df_print`](df_print.md), [Read a column](../read-column.md)
