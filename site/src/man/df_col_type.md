# df_col_type

## NAME

`df_col_type` - returns the element type of a column

## SYNOPSIS

```c
#include "df.h"

df_type df_col_type(const df_t *df, size_t idx)
```

## DESCRIPTION

`df_col_type` returns the element type of a column.
Compare 64-bit columns with `DF_T_INT64` and `DF_T_UINT64`.

| Argument | Meaning |
|---|---|
| `df` | The dataframe. |
| `idx` | The position, from 0. |

## RETURN VALUE

A `df_type`, such as `DF_T_DOUBLE` or `DF_T_STR`.

## ERRORS

No such column: `DF_T_OTHER`. Then `df_error` gives the message.

## EXAMPLES

```c
{{#include ../../examples/read-column-df_col_type.c}}
```

Output:

```text
{{#include ../../examples/read-column-df_col_type.out}}
```

## SEE ALSO

[Read a column](../read-column.md)
