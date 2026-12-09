# df_filter

## NAME

`df_filter` - keeps the rows where the expression is true

## SYNOPSIS

```c
#include "df.h"

df_filter(df, i, expression)
```

## DESCRIPTION

`df_filter` keeps the rows where the expression is true.
`i` is the row number. Column pointers stay valid.

| Argument | Meaning |
|---|---|
| `df` | The dataframe. |
| `i` | A name for the row number. |
| `expression` | The test for one row. |

## RETURN VALUE

Nothing. Check `df_ok`.

## ERRORS

Memory runs out. No row is removed. Then `df_error` gives the message.
If `df` has failed before, `df_filter` does nothing.

## CAVEATS

A null reads as 0. Test `df_is_null` in the expression.

## EXAMPLES

```c
{{#include ../../examples/rows-df_filter.c}}
```

Output:

```text
{{#include ../../examples/rows-df_filter.out}}
```

## SEE ALSO

[`df_head`](df_head.md), [`df_tail`](df_tail.md), [`df_slice`](df_slice.md), [`df_sort`](df_sort.md), [`df_sort_by`](df_sort_by.md), [`df_asc`](df_asc.md), [`df_desc`](df_desc.md), [`df_drop_nulls`](df_drop_nulls.md), [`df_drop_any_null`](df_drop_any_null.md), [`df_shrink`](df_shrink.md), [Rows](../rows.md)
