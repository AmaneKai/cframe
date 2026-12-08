# df_set_threads

## NAME

`df_set_threads` - sets how many threads CFrames may use

## SYNOPSIS

```c
#define DF_THREADS      /* add -pthread on Linux */
#include "df.h"

void df_set_threads(int n)
```

## DESCRIPTION

`df_set_threads` sets how many threads CFrames may use.
Use 0 for one thread for each core, which is the default.
It does nothing if you did not define `DF_THREADS`.

| Argument | Meaning |
|---|---|
| `n` | The most threads, or 0. |

## RETURN VALUE

Nothing.

## ERRORS

This function does not report errors.

## EXAMPLES

```c
{{#include ../../examples/threads-df_set_threads.c}}
```

Output:

```text
{{#include ../../examples/threads-df_set_threads.out}}
```

## SEE ALSO

[`df_threads`](df_threads.md), [Build options](../options.md)
