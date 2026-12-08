# df_str_lower

## NAME

`df_str_lower` - makes every string lower case

## SYNOPSIS

```c
#include "df.h"

bool df_str_lower(void *col)
```

## DESCRIPTION

`df_str_lower` makes every string lower case. It changes ASCII letters only.

| Argument | Meaning |
|---|---|
| `col` | A string column. |

## RETURN VALUE

`true`.

## ERRORS

The column does not hold strings: `false`. Then `df_error` gives the message.

## EXAMPLES

```c
{{#include ../../examples/change-df_str_lower.c}}
```

Output:

```text
{{#include ../../examples/change-df_str_lower.out}}
```

## SEE ALSO

[`df_set`](df_set.md), [`df_set_null`](df_set_null.md), [`df_fill_null`](df_fill_null.md), [`df_str_trim`](df_str_trim.md), [`df_str_upper`](df_str_upper.md), [Change values](../change.md)
