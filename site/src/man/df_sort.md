# df_sort

## NAME

`df_sort` - sorts rows by one column

## SYNOPSIS

```c
#include "df.h"

bool df_sort(df_t *df, const char *col, df_order order)
```

## DESCRIPTION

`df_sort` sorts rows by one column. Use `DF_ASC` or `DF_DESC`.
Equal rows keep their order. Nulls come last.

| Argument | Meaning |
|---|---|
| `df` | The dataframe. |
| `col` | The column name. |
| `order` | `DF_ASC` or `DF_DESC`. |

## RETURN VALUE

`true`.

## ERRORS

No such column: `false`. No row moves. Then `df_error` gives the message.

## EXAMPLES

```c
{{#include ../../examples/rows-df_sort.c}}
```

Output:

```text
{{#include ../../examples/rows-df_sort.out}}
```

## SEE ALSO

[`df_filter`](df_filter.md), [`df_head`](df_head.md), [`df_tail`](df_tail.md), [`df_slice`](df_slice.md), [`df_sort_by`](df_sort_by.md), [`df_asc`](df_asc.md), [`df_desc`](df_desc.md), [`df_drop_nulls`](df_drop_nulls.md), [`df_drop_any_null`](df_drop_any_null.md), [`df_shrink`](df_shrink.md), [Rows](../rows.md)
