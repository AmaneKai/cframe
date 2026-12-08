# Build options

Define these macros before you include `df.h`.

| Macro | Effect |
|---|---|
| `DF_IMPLEMENTATION` | Adds the function bodies. Use it in one file. |
| `DF_THREADS` | Lets Parquet reading and sorting use several threads. |
| `DF_STATIC` | Makes every function `static`. |
| `DF_ASSERT` | Replaces `assert` for programming mistakes. |
| `DF_MALLOC`, `DF_REALLOC`, `DF_CALLOC`, `DF_FREE` | Replace the memory functions. Define all four. |
| `DF_VERSION` | The version text. You read it. |

This program counts the memory blocks that CFrames uses.

```c
{{#include ../examples/options-custom-memory.c}}
```

Output:

```text
{{#include ../examples/options-custom-memory.out}}
```
