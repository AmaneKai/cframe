# df_print

## NAME

`df_print` - prints a table

## SYNOPSIS

```c
#include "df.h"

void df_print(const df_t *df, size_t max_rows)
```

## DESCRIPTION

`df_print` prints a table. It prints the first `max_rows` rows.
Use 0 to print all rows.

| Argument | Meaning |
|---|---|
| `df` | The dataframe. |
| `max_rows` | The rows to print, or 0 for all. |

## RETURN VALUE

Nothing. It writes to the screen.

## ERRORS

This function does not report errors.

## EXAMPLES

```c
{{#include ../../examples/read-column-df_print.c}}
```

Output:

```text
{{#include ../../examples/read-column-df_print.out}}
```

## SEE ALSO

[`df_col`](df_col.md), [`df_col_at`](df_col_at.md), [`df_nrows`](df_nrows.md), [`df_len`](df_len.md), [`df_cap`](df_cap.md), [`df_null_count`](df_null_count.md), [`df_col_name`](df_col_name.md), [`df_is_null`](df_is_null.md), [Read a column](../read-column.md)
