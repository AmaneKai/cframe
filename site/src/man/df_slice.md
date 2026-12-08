# df_slice

## NAME

`df_slice` - keeps `count` rows, starting at row `offset`

## SYNOPSIS

```c
#include "df.h"

bool df_slice(df_t *df, size_t offset, size_t count)
```

## DESCRIPTION

`df_slice` keeps `count` rows, starting at row `offset`.

| Argument | Meaning |
|---|---|
| `df` | The dataframe. |
| `offset` | The first row to keep. |
| `count` | The number of rows. |

## RETURN VALUE

`true`.

## ERRORS

`df` is `NULL`: `false`. Then `df_error` gives the message.

## EXAMPLES

```c
{{#include ../../examples/rows-df_slice.c}}
```

Output:

```text
{{#include ../../examples/rows-df_slice.out}}
```

## SEE ALSO

[`df_filter`](df_filter.md), [`df_head`](df_head.md), [`df_tail`](df_tail.md), [`df_sort`](df_sort.md), [`df_sort_by`](df_sort_by.md), [`df_asc`](df_asc.md), [`df_desc`](df_desc.md), [`df_drop_nulls`](df_drop_nulls.md), [`df_drop_any_null`](df_drop_any_null.md), [`df_shrink`](df_shrink.md), [Rows](../rows.md)
