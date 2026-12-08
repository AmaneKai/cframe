# df_top

## NAME

`df_top` - keeps the rows with the smallest or largest values

## SYNOPSIS

```c
#include "df.h"

bool df_top(df_t *df, const char *col, size_t n, df_order order)
```

## DESCRIPTION

`df_top` keeps the rows with the smallest or largest values.
The result equals `df_sort` and then `df_head`.
It does not sort every row, so it is faster for a small `n`.

| Argument | Meaning |
|---|---|
| `df` | The dataframe. |
| `col` | The column to compare. |
| `n` | The rows to keep. |
| `order` | `DF_DESC` for the largest, `DF_ASC` for the smallest. |

## RETURN VALUE

`true`.

## ERRORS

No such column, or memory runs out: `false`. Then `df_error` gives the message.

## EXAMPLES

```c
{{#include ../../examples/rows-df_top.c}}
```

Output:

```text
{{#include ../../examples/rows-df_top.out}}
```

## SEE ALSO

[`df_append`](df_append.md), [Rows](../rows.md)
