# df_cap

## NAME

`df_cap` - returns how many values fit before the column needs more memory

## SYNOPSIS

```c
#include "df.h"

size_t df_cap(col)
```

## DESCRIPTION

`df_cap` returns how many values fit before the column needs more memory.

| Argument | Meaning |
|---|---|
| `col` | A column. |

## RETURN VALUE

The capacity. 0 for `NULL`.

## ERRORS

This function does not report errors.

## EXAMPLES

```c
{{#include ../../examples/read-column-df_cap.c}}
```

Output:

```text
{{#include ../../examples/read-column-df_cap.out}}
```

## SEE ALSO

[`df_col`](df_col.md), [`df_col_at`](df_col_at.md), [`df_nrows`](df_nrows.md), [`df_len`](df_len.md), [`df_null_count`](df_null_count.md), [`df_col_name`](df_col_name.md), [`df_is_null`](df_is_null.md), [`df_print`](df_print.md), [Read a column](../read-column.md)
