# df_nunique

## NAME

`df_nunique` - counts the different values of each group

## SYNOPSIS

```c
#include "df.h"

df_nunique(col, alias)
```

## DESCRIPTION

`df_nunique` counts the different values of each group.
It does not count nulls.

For the share of rows that pass a test, take `df_mean` of a `bool` column.

| Argument | Meaning |
|---|---|
| `col` | The column to read. |
| `alias` | The result column name. |

## RETURN VALUE

An `int64_t` column.

## ERRORS

This function does not report errors.

## CAVEATS

Null is not counted. Polars `n_unique` counts null as one value.

## EXAMPLES

```c
{{#include ../../examples/group-df_nunique.c}}
```

Output:

```text
{{#include ../../examples/group-df_nunique.out}}
```

## SEE ALSO

[Group](../group.md)
