# df_clone

## NAME

`df_clone` - makes a copy that you can change on its own

## SYNOPSIS

```c
#include "df.h"

df_t *df_clone(const df_t *df)
```

## DESCRIPTION

`df_clone` makes a copy that you can change on its own.
The copy shares string text with the original, so it uses little memory.
It returns `NULL` on failure. You free the copy.

| Argument | Meaning |
|---|---|
| `df` | The dataframe. |

## RETURN VALUE

A copy that you free.

## ERRORS

`df` is `NULL`, or memory runs out: `NULL`. Then `df_error` gives the message.

## EXAMPLES

```c
{{#include ../../examples/make-df_clone.c}}
```

Output:

```text
{{#include ../../examples/make-df_clone.out}}
```

## SEE ALSO

[`df_new`](df_new.md), [`df_free`](df_free.md), [`df_series`](df_series.md), [`df_from`](df_from.md), [`DF_NULL`](DF_NULL.md), [`df_push`](df_push.md), [`df_push_null`](df_push_null.md), [`df_col_free`](df_col_free.md), [Make and free](../make.md)
