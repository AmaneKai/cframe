# df_series

## NAME

`df_series` - makes one named column of type `T` from a list of values

## SYNOPSIS

```c
#include "df.h"

T *df_series(name, T, ...)
```

## DESCRIPTION

`df_series` makes one named column of type `T` from a list of values.
Write `DF_NULL` for a missing value. A string column copies each string.
It returns `NULL` on failure.

| Argument | Meaning |
|---|---|
| `name` | The column name. |
| `T` | The element type. |
| `...` | The values. |

## RETURN VALUE

A column of type `T *`.

## ERRORS

Memory runs out: `NULL`. Then `df_error` gives the message.

## EXAMPLES

```c
{{#include ../../examples/make-df_series.c}}
```

Output:

```text
{{#include ../../examples/make-df_series.out}}
```

## SEE ALSO

[`df_new`](df_new.md), [`df_free`](df_free.md), [`df_clone`](df_clone.md), [`df_from`](df_from.md), [`DF_NULL`](DF_NULL.md), [`df_push`](df_push.md), [`df_push_null`](df_push_null.md), [`df_col_free`](df_col_free.md), [Make and free](../make.md)
