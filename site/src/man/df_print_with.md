# df_print_with

## NAME

`df_print_with` - prints a table with your number format

## SYNOPSIS

```c
#include "df.h"

df_print_with(df, ...)
```

## DESCRIPTION

`df_print_with` prints a table with your number format.
`max_rows` limits the rows. `float_decimals` sets the decimal places.
`thousands_sep` groups the digits of float columns.
`group_cols` names the columns to group instead.

| Argument | Meaning |
|---|---|
| `df` | The dataframe. |
| `...` | Options to set, such as `.delim = ';'`. At least one. |

## RETURN VALUE

Nothing.

## ERRORS

This function does not report errors.

## EXAMPLES

```c
{{#include ../../examples/read-column-df_print_with.c}}
```

Output:

```text
{{#include ../../examples/read-column-df_print_with.out}}
```

## SEE ALSO

[Read a column](../read-column.md)
