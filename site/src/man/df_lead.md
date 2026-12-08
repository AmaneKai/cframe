# df_lead

## NAME

`df_lead` - gives the value from a later row

## SYNOPSIS

```c
#include "df.h"

df_window_spec df_lead(const char *col, size_t k)
```

## DESCRIPTION

`df_lead` gives the value from `k` rows later in the group.
Pass it to `df_window`.

| Argument | Meaning |
|---|---|
| `col` | The column to read. |
| `k` | How many rows ahead. |

## RETURN VALUE

A description for `df_window`.

## ERRORS

This function does not report errors.

## EXAMPLES

```c
{{#include ../../examples/window-df_lead.c}}
```

Output:

```text
{{#include ../../examples/window-df_lead.out}}
```

## SEE ALSO

[`df_window`](df_window.md), [`df_cumsum`](df_cumsum.md), [`df_cummin`](df_cummin.md), [`df_cummax`](df_cummax.md), [`df_row_number`](df_row_number.md), [`df_rank`](df_rank.md), [Window functions](../window.md)
