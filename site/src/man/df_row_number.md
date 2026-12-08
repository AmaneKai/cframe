# df_row_number

## NAME

`df_row_number` - numbers the rows of each group from 1

## SYNOPSIS

```c
#include "df.h"

df_window_spec df_row_number(void)
```

## DESCRIPTION

`df_row_number` numbers the rows of each group from 1.
Pass it to `df_window`.

## RETURN VALUE

A description for `df_window`.

## ERRORS

This function does not report errors.

## EXAMPLES

```c
{{#include ../../examples/window-df_row_number.c}}
```

Output:

```text
{{#include ../../examples/window-df_row_number.out}}
```

## SEE ALSO

[`df_window`](df_window.md), [`df_cumsum`](df_cumsum.md), [`df_cummin`](df_cummin.md), [`df_cummax`](df_cummax.md), [`df_rank`](df_rank.md), [`df_lag`](df_lag.md), [Window functions](../window.md)
