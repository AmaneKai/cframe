# df_push

## NAME

`df_push` - adds one value to a column that no dataframe owns

## SYNOPSIS

```c
#include "df.h"

bool df_push(col, value)
```

## DESCRIPTION

`df_push` adds one value to a column that no dataframe owns.
Start with a `NULL` pointer. The column can move, so pass the variable itself.
It returns `false` if memory runs out.

| Argument | Meaning |
|---|---|
| `col` | A column variable that no dataframe owns. |
| `value` | The value to add. |

## RETURN VALUE

`true`.

## ERRORS

Memory runs out: `false`. A wrong type stops the program. Then `df_error` gives the message.

## CAVEATS

Pass a plain variable. The macro reads `col` more than once.

## EXAMPLES

```c
{{#include ../../examples/make-df_push.c}}
```

Output:

```text
{{#include ../../examples/make-df_push.out}}
```

## SEE ALSO

[`df_new`](df_new.md), [`df_free`](df_free.md), [`df_clone`](df_clone.md), [`df_series`](df_series.md), [`df_from`](df_from.md), [`DF_NULL`](DF_NULL.md), [`df_push_null`](df_push_null.md), [`df_col_free`](df_col_free.md), [Make and free](../make.md)
