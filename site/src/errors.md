# Errors

Two functions report what went wrong.

| Name | What it does |
|---|---|
| [`df_error`](man/df_error.md) | returns a message about the latest failure in this thread |
| [`df_ok`](man/df_ok.md) | returns `false` if any change to the dataframe failed |
| [`df_set_failed`](man/df_set_failed.md) | marks a dataframe as failed with your message |

## Mistakes that stop the program

Some mistakes are bugs in your code. CFrames then calls `DF_ASSERT`, which stops the program.

- You push to a column that a dataframe owns.
- You push or set a value with the wrong pointer type.
- You write `DF_NULL` inside an expression.

Define `DF_ASSERT` before you include `df.h` to change this behaviour.
