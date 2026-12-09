# df_group_min

## NAME

`df_group_min` - puts the smallest value of a group on each of its rows

## SYNOPSIS

```c
#include "df.h"

df_window_spec df_group_min(const char *col)
```

## DESCRIPTION

`df_group_min` puts the smallest value of a group on each of its rows.
Rows with a null get it too.
Pass it to `df_window`.

| Argument | Meaning |
|---|---|
| `col` | The column to read. |

## RETURN VALUE

A description for `df_window`.

## ERRORS

A `uint64_t` value above the `int64_t` range stops `df_window` with an error.

## EXAMPLES

```c
{{#include ../../examples/window-df_group_min.c}}
```

Output:

```text
{{#include ../../examples/window-df_group_min.out}}
```

## SEE ALSO

[Window functions](../window.md)
