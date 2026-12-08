# df_new

## NAME

`df_new` - makes an empty dataframe

## SYNOPSIS

```c
#include "df.h"

df_t *df_new(void)
```

## DESCRIPTION

`df_new` makes an empty dataframe. Add columns with `df_add`.
It returns `NULL` if memory runs out.

## RETURN VALUE

An empty dataframe.

## ERRORS

Memory runs out: `NULL`. Then `df_error` gives the message.

## EXAMPLES

```c
{{#include ../../examples/make-df_new.c}}
```

Output:

```text
{{#include ../../examples/make-df_new.out}}
```

## SEE ALSO

[`df_free`](df_free.md), [`df_clone`](df_clone.md), [`df_series`](df_series.md), [`df_from`](df_from.md), [`DF_NULL`](DF_NULL.md), [`df_push`](df_push.md), [`df_push_null`](df_push_null.md), [`df_col_free`](df_col_free.md), [Make and free](../make.md)
