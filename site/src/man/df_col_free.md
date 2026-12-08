# df_col_free

## NAME

`df_col_free` - frees a column that is not in a dataframe

## SYNOPSIS

```c
#include "df.h"

void df_col_free(col)
```

## DESCRIPTION

`df_col_free` frees a column that is not in a dataframe.
Then it sets your pointer to `NULL`.

| Argument | Meaning |
|---|---|
| `col` | A column variable that no dataframe owns. |

## RETURN VALUE

Nothing. It sets the pointer to `NULL`.

## ERRORS

This function does not report errors.

## CAVEATS

Do not call it on a column that a dataframe owns. `df_free` frees that column.

## EXAMPLES

```c
{{#include ../../examples/make-df_col_free.c}}
```

Output:

```text
{{#include ../../examples/make-df_col_free.out}}
```

## SEE ALSO

[`df_new`](df_new.md), [`df_free`](df_free.md), [`df_clone`](df_clone.md), [`df_series`](df_series.md), [`df_from`](df_from.md), [`DF_NULL`](DF_NULL.md), [`df_push`](df_push.md), [`df_push_null`](df_push_null.md), [Make and free](../make.md)
