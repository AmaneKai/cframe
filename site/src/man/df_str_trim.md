# df_str_trim

## NAME

`df_str_trim` - removes spaces from both ends of every string

## SYNOPSIS

```c
#include "df.h"

bool df_str_trim(void *col)
```

## DESCRIPTION

`df_str_trim` removes spaces from both ends of every string.

| Argument | Meaning |
|---|---|
| `col` | A string column. |

## RETURN VALUE

`true`.

## ERRORS

The column does not hold strings: `false`. Then `df_error` gives the message.

## EXAMPLES

```c
{{#include ../../examples/change-df_str_trim.c}}
```

Output:

```text
{{#include ../../examples/change-df_str_trim.out}}
```

## SEE ALSO

[`df_set`](df_set.md), [`df_set_null`](df_set_null.md), [`df_fill_null`](df_fill_null.md), [`df_str_lower`](df_str_lower.md), [`df_str_upper`](df_str_upper.md), [Change values](../change.md)
