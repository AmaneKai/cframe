# df_push_null

## NAME

`df_push_null` - adds a missing value to a column

## SYNOPSIS

```c
#include "df.h"

bool df_push_null(col)
```

## DESCRIPTION

`df_push_null` adds a missing value to a column.
It works for every type.

| Argument | Meaning |
|---|---|
| `col` | A column variable that no dataframe owns. |

## RETURN VALUE

`true`.

## ERRORS

Memory runs out: `false`. Then `df_error` gives the message.

## EXAMPLES

```c
{{#include ../../examples/make-df_push_null.c}}
```

Output:

```text
{{#include ../../examples/make-df_push_null.out}}
```

## SEE ALSO

[`df_new`](df_new.md), [`df_free`](df_free.md), [`df_clone`](df_clone.md), [`df_series`](df_series.md), [`df_from`](df_from.md), [`DF_NULL`](DF_NULL.md), [`df_push`](df_push.md), [`df_col_free`](df_col_free.md), [Make and free](../make.md)
