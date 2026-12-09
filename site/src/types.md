# Types and nulls

Each column has one C type. You must ask for that same type.

## Which type does a column have?

| Source | Whole numbers | Decimals | Text | True or false | Dates |
|---|---|---|---|---|---|
| CSV | `int64_t` | `double` | `char *` | `bool`, if every value is `true` or `false` | Ask with `DF_CSV_DATE` or `DF_CSV_DATETIME` |
| Parquet | Same width as the file | `float` or `double` | `char *` | `bool` | `df_date` or `df_datetime` |
| Your code | The type you wrote | The type you wrote | `char *` | `bool` | `df_date` or `df_datetime` |

> **Warning:** `int` and `int64_t` are different types. `df_col` returns `NULL` for the wrong one.

## Find the type of a column

`df_col` returns `NULL` for a wrong type. You can try each type in turn.

```c
{{#include ../examples/types-Find-the-type-of-a-column.c}}
```

Output:

```text
{{#include ../examples/types-Find-the-type-of-a-column.out}}
```

## Convert a column to another type

`df_derive` makes a new column with the type you choose.
Then drop the old column and rename the new one.

```c
{{#include ../examples/types-Convert-a-column-to-another-type.c}}
```

Output:

```text
{{#include ../examples/types-Convert-a-column-to-another-type.out}}
```

## Text to number

Use `strtol` for each string. The row stays null if the text is not a number.

```c
{{#include ../examples/types-Text-to-number.c}}
```

Output:

```text
{{#include ../examples/types-Text-to-number.out}}
```
