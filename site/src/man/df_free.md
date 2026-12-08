# df_free

## NAME

`df_free` - frees the dataframe, its columns and its strings

## SYNOPSIS

```c
#include "df.h"

void df_free(df_t *df)
```

## DESCRIPTION

`df_free` frees the dataframe, its columns and its strings.
You can pass `NULL`. Column pointers from this dataframe become invalid.

| Argument | Meaning |
|---|---|
| `df` | The dataframe, or `NULL`. |

## RETURN VALUE

Nothing.

## ERRORS

This function does not report errors.

## EXAMPLES

```c
{{#include ../../examples/make-df_free.c}}
```

Output:

```text
{{#include ../../examples/make-df_free.out}}
```

## SEE ALSO

[`df_new`](df_new.md), [`df_clone`](df_clone.md), [`df_series`](df_series.md), [`df_from`](df_from.md), [`DF_NULL`](DF_NULL.md), [`df_push`](df_push.md), [`df_push_null`](df_push_null.md), [`df_col_free`](df_col_free.md), [Make and free](../make.md)
