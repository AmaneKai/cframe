# df_set_failed

## NAME

`df_set_failed` - marks a dataframe as failed with your message

## SYNOPSIS

```c
#include "df.h"

void df_set_failed(df_t *df, const char *message)
```

## DESCRIPTION

`df_set_failed` marks a dataframe as failed with your message.
Use it in your own functions that check input.
Then one `df_ok` covers your checks too.

| Argument | Meaning |
|---|---|
| `df` | The dataframe. It may be `NULL`: then only `df_error` changes. |
| `message` | The text for `df_error` and `df_error_of`. |

## RETURN VALUE

Nothing.

## ERRORS

This function does not report errors.

## EXAMPLES

```c
{{#include ../../examples/errors-df_set_failed.c}}
```

Output:

```text
{{#include ../../examples/errors-df_set_failed.out}}
```

## SEE ALSO

[Errors](../errors.md)
