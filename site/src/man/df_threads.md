# df_threads

## NAME

`df_threads` - returns how many threads CFrames will use

## SYNOPSIS

```c
#define DF_THREADS      /* add -pthread on Linux */
#include "df.h"

int df_threads(void)
```

## DESCRIPTION

`df_threads` returns how many threads CFrames will use.
It returns 1 if you did not define `DF_THREADS`.

## RETURN VALUE

The number of threads.

## ERRORS

This function does not report errors.

## EXAMPLES

```c
{{#include ../../examples/threads-df_threads.c}}
```

Output:

```text
{{#include ../../examples/threads-df_threads.out}}
```

## SEE ALSO

[`df_set_threads`](df_set_threads.md), [Build options](../options.md)
