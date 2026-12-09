# df_error_of

## NAME

`df_error_of` - returns why a dataframe failed first

## SYNOPSIS

```c
#include "df.h"

const char *df_error_of(const df_t *df)
```

## DESCRIPTION

`df_error_of` returns the message of the first failure of a dataframe.
The message stays with the dataframe, so later calls do not replace it.
`df_error` does not have this property: any later failure replaces its message.
Use `df_error_of` when you check `df_ok` once, after several steps.

| Argument | Meaning |
|---|---|
| `df` | The dataframe. For `NULL`, the result is the same as `df_error`. |

## RETURN VALUE

The message, or empty text if the dataframe has not failed.
The text belongs to the dataframe. It is valid until you free it.

## ERRORS

This function does not report errors.

## EXAMPLES

```c
{{#include ../../examples/errors-df_error_of.c}}
```

Output:

```text
{{#include ../../examples/errors-df_error_of.out}}
```

## SEE ALSO

[`df_error`](df_error.md), [`df_ok`](df_ok.md), [`df_set_failed`](df_set_failed.md), [Errors](../errors.md)
