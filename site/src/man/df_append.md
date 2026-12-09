# df_append

## NAME

`df_append` - adds the rows of one dataframe below another

## SYNOPSIS

```c
#include "df.h"

bool df_append(df_t *df, const df_t *more)
```

## DESCRIPTION

`df_append` adds the rows of one dataframe below another.
Columns are matched by name, and their types must be equal.
Columns with an empty name match in order.
An empty dataframe from `df_new` takes every column.
Column pointers of `df` can move.

| Argument | Meaning |
|---|---|
| `df` | The dataframe that grows. |
| `more` | The rows to add. It does not change. |

## RETURN VALUE

`true`.

## ERRORS

Names or types differ: `false`. No row is added. Then `df_error` gives the message.

## EXAMPLES

```c
{{#include ../../examples/rows-df_append.c}}
```

Output:

```text
{{#include ../../examples/rows-df_append.out}}
```

## SEE ALSO

[`df_top`](df_top.md), [Rows](../rows.md)
