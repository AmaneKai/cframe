# df_desc

## NAME

`df_desc` - makes a sort key for descending order, for `df_sort_by`

## SYNOPSIS

```c
#include "df.h"

df_sort_key df_desc(const char *col)
```

## DESCRIPTION

`df_desc` makes a sort key for descending order, for `df_sort_by`.

| Argument | Meaning |
|---|---|
| `col` | The column name. |

## RETURN VALUE

A sort key.

## ERRORS

This function does not report errors.

## EXAMPLES

```c
{{#include ../../examples/rows-df_desc.c}}
```

Output:

```text
{{#include ../../examples/rows-df_desc.out}}
```

## SEE ALSO

[`df_filter`](df_filter.md), [`df_head`](df_head.md), [`df_tail`](df_tail.md), [`df_slice`](df_slice.md), [`df_sort`](df_sort.md), [`df_sort_by`](df_sort_by.md), [`df_asc`](df_asc.md), [`df_drop_nulls`](df_drop_nulls.md), [`df_drop_any_null`](df_drop_any_null.md), [`df_shrink`](df_shrink.md), [Rows](../rows.md)
