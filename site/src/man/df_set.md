# df_set

## NAME

`df_set` - changes one row

## SYNOPSIS

```c
#include "df.h"

bool df_set(col, size_t row, value)
```

## DESCRIPTION

`df_set` changes one row. It also works on a column inside a dataframe.
It clears a null. `DF_NULL` makes the row null.
It returns `false` if the row is past the end or the type is wrong.

| Argument | Meaning |
|---|---|
| `col` | A column. |
| `row` | The row number. |
| `value` | The new value, or `DF_NULL`. |

## RETURN VALUE

`true`.

## ERRORS

The row is past the end or the type is wrong: `false`. Then `df_error` gives the message.

## CAVEATS

Do not use `=` for a string or a null row. Use `df_set`.

## EXAMPLES

```c
{{#include ../../examples/change-df_set.c}}
```

Output:

```text
{{#include ../../examples/change-df_set.out}}
```

## SEE ALSO

[`df_set_null`](df_set_null.md), [`df_fill_null`](df_fill_null.md), [`df_str_trim`](df_str_trim.md), [`df_str_lower`](df_str_lower.md), [`df_str_upper`](df_str_upper.md), [Change values](../change.md)
