# df_nrows

## NAME

`df_nrows` - returns the number of rows

## SYNOPSIS

```c
#include "df.h"

size_t df_nrows(const df_t *df)
```

## DESCRIPTION

`df_nrows` returns the number of rows. It returns 0 for `NULL`.

| Argument | Meaning |
|---|---|
| `df` | The dataframe. |

## RETURN VALUE

The number of rows.

## ERRORS

This function does not report errors.

## EXAMPLES

```c
{{#include ../../examples/read-column-df_nrows.c}}
```

Output:

```text
{{#include ../../examples/read-column-df_nrows.out}}
```

## SEE ALSO

[`df_col`](df_col.md), [`df_col_at`](df_col_at.md), [`df_len`](df_len.md), [`df_cap`](df_cap.md), [`df_null_count`](df_null_count.md), [`df_col_name`](df_col_name.md), [`df_is_null`](df_is_null.md), [`df_print`](df_print.md), [Read a column](../read-column.md)
