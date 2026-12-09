# Errors

These functions report what went wrong.

| Name | What it does |
|---|---|
| [`df_error`](man/df_error.md) | returns a message about the latest failure in this thread |
| [`df_error_of`](man/df_error_of.md) | returns why a dataframe failed first, and keeps it |
| [`df_ok`](man/df_ok.md) | returns `false` if any change to the dataframe failed |
| [`df_set_failed`](man/df_set_failed.md) | marks a dataframe as failed with your message |

## Stop on the first error

For a script, define `DF_EXIT_ON_ERROR` before the include.
Any failure then prints its message and ends the program.
You need no checks after your calls.

```c
#define DF_EXIT_ON_ERROR
#define DF_IMPLEMENTATION
#include "df.h"

int main(void)
{
    df_t *df = df_read_csv("data.csv");   /* never NULL here */
    df_sort(df, "fare", DF_DESC);
    df_print(df, 5);
    df_free(df);
    return 0;
}
```

If the file is missing, the program prints a line that starts with `df error:`.

- Do not use it in a program that must continue after an error.
- It applies to every failure, also `df_col` with a name that does not exist.
- A few functions set no message, so they do not stop: `df_col_sum`, `df_col_mean`, `df_col_min`, `df_col_max`, `df_col_std`, `df_parse_date` and `df_parse_datetime`.
- Define it in the file that has `DF_IMPLEMENTATION`.

## Mistakes that stop the program

Some mistakes are bugs in your code. CFrames then calls `DF_ASSERT`, which stops the program.

- You push to a column that a dataframe owns.
- You push or set a value with the wrong pointer type.
- You write `DF_NULL` inside an expression.

Define `DF_ASSERT` before you include `df.h` to change this behaviour.
