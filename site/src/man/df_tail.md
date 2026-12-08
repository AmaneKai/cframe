# df_tail

## NAME

`df_tail` - keeps the last `n` rows

## SYNOPSIS

```c
#include "df.h"

bool df_tail(df_t *df, size_t n)
```

## DESCRIPTION

`df_tail` keeps the last `n` rows.

| Argument | Meaning |
|---|---|
| `df` | The dataframe. |
| `n` | The rows to keep. |

## RETURN VALUE

`true`.

## ERRORS

`df` is `NULL`: `false`. Then `df_error` gives the message.

## EXAMPLES

```c
{{#include ../../examples/rows-df_tail.c}}
```

Output:

```text
{{#include ../../examples/rows-df_tail.out}}
```

## SEE ALSO

[`df_filter`](df_filter.md), [`df_head`](df_head.md), [`df_slice`](df_slice.md), [`df_sort`](df_sort.md), [`df_sort_by`](df_sort_by.md), [`df_asc`](df_asc.md), [`df_desc`](df_desc.md), [`df_drop_nulls`](df_drop_nulls.md), [`df_drop_any_null`](df_drop_any_null.md), [`df_shrink`](df_shrink.md), [Rows](../rows.md)
