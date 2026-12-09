# df_col_nunique

## NAME

`df_col_nunique` - counts the different values of a column

## SYNOPSIS

```c
#include "df.h"

size_t df_col_nunique(const void *col)
```

## DESCRIPTION

`df_col_nunique` counts the different values of a column.
It does not count nulls.

| Argument | Meaning |
|---|---|
| `col` | The column. |

## RETURN VALUE

The number of different values.

## ERRORS

No column, or memory runs out: 0. Then `df_error` gives the message.

## CAVEATS

Null is not counted. Polars `n_unique` counts null as one value.
For that number, add 1 if `df_null_count(col)` is more than 0.

## EXAMPLES

```c
{{#include ../../examples/statistics-df_col_nunique.c}}
```

Output:

```text
{{#include ../../examples/statistics-df_col_nunique.out}}
```

## SEE ALSO

[Statistics](../statistics.md)
