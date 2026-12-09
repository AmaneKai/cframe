# df_rank

## NAME

`df_rank` - ranks the values of each group

## SYNOPSIS

```c
#include "df.h"

df_window_spec df_rank(const char *col, df_order order)
```

## DESCRIPTION

`df_rank` ranks the values of each group.
The first place is 1. Equal values share a place.
A null or NaN gets no place.
Pass it to `df_window`.

| Argument | Meaning |
|---|---|
| `col` | The column to read. |
| `order` | `DF_DESC` gives place 1 to the largest. |

## RETURN VALUE

A description for `df_window`.

## ERRORS

This function does not report errors.

## EXAMPLES

```c
{{#include ../../examples/window-df_rank.c}}
```

Output:

```text
{{#include ../../examples/window-df_rank.out}}
```

## SEE ALSO

[`df_window`](df_window.md), [`df_cumsum`](df_cumsum.md), [`df_cummin`](df_cummin.md), [`df_cummax`](df_cummax.md), [`df_row_number`](df_row_number.md), [`df_lag`](df_lag.md), [Window functions](../window.md)
