# df_drop_any_null

## NAME

`df_drop_any_null` - removes rows that have a null in any column

## SYNOPSIS

```c
#include "df.h"

bool df_drop_any_null(df_t *df)
```

## DESCRIPTION

`df_drop_any_null` removes rows that have a null in any column.

| Argument | Meaning |
|---|---|
| `df` | The dataframe. |

## RETURN VALUE

`true`.

## ERRORS

`df` is `NULL`: `false`. Then `df_error` gives the message.

## EXAMPLES

```c
{{#include ../../examples/rows-df_drop_any_null.c}}
```

Output:

```text
{{#include ../../examples/rows-df_drop_any_null.out}}
```

## SEE ALSO

[`df_filter`](df_filter.md), [`df_head`](df_head.md), [`df_tail`](df_tail.md), [`df_slice`](df_slice.md), [`df_sort`](df_sort.md), [`df_sort_by`](df_sort_by.md), [`df_asc`](df_asc.md), [`df_desc`](df_desc.md), [`df_drop_nulls`](df_drop_nulls.md), [`df_shrink`](df_shrink.md), [Rows](../rows.md)
