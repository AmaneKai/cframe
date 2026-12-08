# df_from

## NAME

`df_from` - makes a dataframe from named columns of equal length

## SYNOPSIS

```c
#include "df.h"

df_t *df_from(column, ...)
```

## DESCRIPTION

`df_from` makes a dataframe from named columns of equal length.
The dataframe then owns the columns. On failure, `df_from` frees them and returns `NULL`.

| Argument | Meaning |
|---|---|
| `...` | Named columns of equal length. |

## RETURN VALUE

A dataframe that you free.

## ERRORS

A column is `NULL`, lengths differ or names repeat: `NULL`. Then `df_error` gives the message.

## EXAMPLES

```c
{{#include ../../examples/make-df_from.c}}
```

Output:

```text
{{#include ../../examples/make-df_from.out}}
```

## SEE ALSO

[`df_new`](df_new.md), [`df_free`](df_free.md), [`df_clone`](df_clone.md), [`df_series`](df_series.md), [`DF_NULL`](DF_NULL.md), [`df_push`](df_push.md), [`df_push_null`](df_push_null.md), [`df_col_free`](df_col_free.md), [Make and free](../make.md)
