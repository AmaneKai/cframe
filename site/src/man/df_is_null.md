# df_is_null

## NAME

`df_is_null` - returns `true` if row `i` is null

## SYNOPSIS

```c
#include "df.h"

bool df_is_null(col, size_t i)
```

## DESCRIPTION

`df_is_null` returns `true` if row `i` is null.

| Argument | Meaning |
|---|---|
| `col` | A column. |
| `i` | The row number. |

## RETURN VALUE

`true` for a null.

## ERRORS

This function does not report errors.

## CAVEATS

It does not check that `i` is inside the column.

## EXAMPLES

```c
{{#include ../../examples/read-column-df_is_null.c}}
```

Output:

```text
{{#include ../../examples/read-column-df_is_null.out}}
```

## SEE ALSO

[`df_col`](df_col.md), [`df_col_at`](df_col_at.md), [`df_nrows`](df_nrows.md), [`df_len`](df_len.md), [`df_cap`](df_cap.md), [`df_null_count`](df_null_count.md), [`df_col_name`](df_col_name.md), [`df_print`](df_print.md), [Read a column](../read-column.md)
