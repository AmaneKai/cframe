# df_set_null

## NAME

`df_set_null` - makes one row null

## SYNOPSIS

```c
#include "df.h"

bool df_set_null(void *col, size_t row)
```

## DESCRIPTION

`df_set_null` makes one row null.

| Argument | Meaning |
|---|---|
| `col` | A column. |
| `row` | The row number. |

## RETURN VALUE

`true`.

## ERRORS

The row is past the end: `false`. Then `df_error` gives the message.

## EXAMPLES

```c
{{#include ../../examples/change-df_set_null.c}}
```

Output:

```text
{{#include ../../examples/change-df_set_null.out}}
```

## SEE ALSO

[`df_set`](df_set.md), [`df_fill_null`](df_fill_null.md), [`df_str_trim`](df_str_trim.md), [`df_str_lower`](df_str_lower.md), [`df_str_upper`](df_str_upper.md), [Change values](../change.md)
