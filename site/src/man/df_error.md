# df_error

## NAME

`df_error` - returns a message about the latest failure in this thread

## SYNOPSIS

```c
#include "df.h"

const char *df_error(void)
```

## DESCRIPTION

`df_error` returns a message about the latest failure in this thread.
A later success does not clear it. Read it only after a function reports a failure.

## RETURN VALUE

The message of the latest failure, or empty text.

## ERRORS

This function does not report errors.

## EXAMPLES

```c
{{#include ../../examples/errors-df_error.c}}
```

Output:

```text
{{#include ../../examples/errors-df_error.out}}
```

## SEE ALSO

[`df_error_of`](df_error_of.md), [`df_ok`](df_ok.md), [Errors](../errors.md)
