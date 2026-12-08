# df_sort_by

## NAME

`df_sort_by` - sorts rows by several columns

## SYNOPSIS

```c
#include "df.h"

bool df_sort_by(df_t *df, key, ...)
```

## DESCRIPTION

`df_sort_by` sorts rows by several columns. The first key is the most important.

| Argument | Meaning |
|---|---|
| `df` | The dataframe. |
| `...` | Sort keys from `df_asc` and `df_desc`. |

## RETURN VALUE

`true`.

## ERRORS

A column is missing: `false`. No row moves. Then `df_error` gives the message.

## EXAMPLES

```c
{{#include ../../examples/rows-df_sort_by.c}}
```

Output:

```text
{{#include ../../examples/rows-df_sort_by.out}}
```

## SEE ALSO

[`df_filter`](df_filter.md), [`df_head`](df_head.md), [`df_tail`](df_tail.md), [`df_slice`](df_slice.md), [`df_sort`](df_sort.md), [`df_asc`](df_asc.md), [`df_desc`](df_desc.md), [`df_drop_nulls`](df_drop_nulls.md), [`df_drop_any_null`](df_drop_any_null.md), [`df_shrink`](df_shrink.md), [Rows](../rows.md)
