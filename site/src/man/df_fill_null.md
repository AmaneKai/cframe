# df_fill_null

## NAME

`df_fill_null` - replaces every null in a column with one value

## SYNOPSIS

```c
#include "df.h"

bool df_fill_null(col, value)
```

## DESCRIPTION

`df_fill_null` replaces every null in a column with one value.
It refuses `DF_NULL` as the value.

| Argument | Meaning |
|---|---|
| `col` | A column. |
| `value` | The value for the nulls. |

## RETURN VALUE

`true`.

## ERRORS

The type is wrong: `false`. `DF_NULL` as the value stops the program. Then `df_error` gives the message.
A `NULL` string value also gives `false`.

## EXAMPLES

```c
{{#include ../../examples/change-df_fill_null.c}}
```

Output:

```text
{{#include ../../examples/change-df_fill_null.out}}
```

## SEE ALSO

[`df_set`](df_set.md), [`df_set_null`](df_set_null.md), [`df_str_trim`](df_str_trim.md), [`df_str_lower`](df_str_lower.md), [`df_str_upper`](df_str_upper.md), [Change values](../change.md)
