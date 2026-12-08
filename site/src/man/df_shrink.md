# df_shrink

## NAME

`df_shrink` - frees the memory that removed rows left behind

## SYNOPSIS

```c
#include "df.h"

bool df_shrink(df_t *df)
```

## DESCRIPTION

`df_shrink` frees the memory that removed rows left behind.

| Argument | Meaning |
|---|---|
| `df` | The dataframe. |

## RETURN VALUE

`true`.

## ERRORS

Memory cannot be moved: `false`. No data is lost. Then `df_error` gives the message.

## CAVEATS

It moves the columns. Get your column pointers again with `df_col`.

## EXAMPLES

```c
{{#include ../../examples/rows-df_shrink.c}}
```

Output:

```text
{{#include ../../examples/rows-df_shrink.out}}
```

## SEE ALSO

[`df_filter`](df_filter.md), [`df_head`](df_head.md), [`df_tail`](df_tail.md), [`df_slice`](df_slice.md), [`df_sort`](df_sort.md), [`df_sort_by`](df_sort_by.md), [`df_asc`](df_asc.md), [`df_desc`](df_desc.md), [`df_drop_nulls`](df_drop_nulls.md), [`df_drop_any_null`](df_drop_any_null.md), [Rows](../rows.md)
