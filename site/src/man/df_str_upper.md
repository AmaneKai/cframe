# df_str_upper

## NAME

`df_str_upper` - makes every string upper case

## SYNOPSIS

```c
#include "df.h"

bool df_str_upper(void *col)
```

## DESCRIPTION

`df_str_upper` makes every string upper case. It changes ASCII letters only.

| Argument | Meaning |
|---|---|
| `col` | A string column. |

## RETURN VALUE

`true`.

## ERRORS

The column does not hold strings: `false`. Then `df_error` gives the message.

## EXAMPLES

```c
{{#include ../../examples/change-df_str_upper.c}}
```

Output:

```text
{{#include ../../examples/change-df_str_upper.out}}
```

## SEE ALSO

[`df_set`](df_set.md), [`df_set_null`](df_set_null.md), [`df_fill_null`](df_fill_null.md), [`df_str_trim`](df_str_trim.md), [`df_str_lower`](df_str_lower.md), [Change values](../change.md)
