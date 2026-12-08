# df_ok

## NAME

`df_ok` - returns `false` if any change to the dataframe failed

## SYNOPSIS

```c
#include "df.h"

bool df_ok(const df_t *df)
```

## DESCRIPTION

`df_ok` returns `false` if any change to the dataframe failed.
It also returns `false` for `NULL`. The mark never clears.

| Argument | Meaning |
|---|---|
| `df` | The dataframe. |

## RETURN VALUE

`true` if every change worked.

## ERRORS

This function does not report errors.

## EXAMPLES

```c
{{#include ../../examples/errors-df_ok.c}}
```

Output:

```text
{{#include ../../examples/errors-df_ok.out}}
```

## SEE ALSO

[`df_error`](df_error.md), [Errors](../errors.md)
