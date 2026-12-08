# df_drop_nulls

## NAME

`df_drop_nulls` - removes rows that have a null in the named columns

## SYNOPSIS

```c
#include "df.h"

bool df_drop_nulls(df_t *df, name, ...)
```

## DESCRIPTION

`df_drop_nulls` removes rows that have a null in the named columns.

| Argument | Meaning |
|---|---|
| `df` | The dataframe. |
| `...` | Column names. |

## RETURN VALUE

`true`.

## ERRORS

A column is missing: `false`. Then `df_error` gives the message.

## EXAMPLES

```c
{{#include ../../examples/rows-df_drop_nulls.c}}
```

Output:

```text
{{#include ../../examples/rows-df_drop_nulls.out}}
```

## SEE ALSO

[`df_filter`](df_filter.md), [`df_head`](df_head.md), [`df_tail`](df_tail.md), [`df_slice`](df_slice.md), [`df_sort`](df_sort.md), [`df_sort_by`](df_sort_by.md), [`df_asc`](df_asc.md), [`df_desc`](df_desc.md), [`df_drop_any_null`](df_drop_any_null.md), [`df_shrink`](df_shrink.md), [Rows](../rows.md)
