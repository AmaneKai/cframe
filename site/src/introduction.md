# CFrames

CFrames is a dataframe library for C.
It reads CSV and Parquet files into tables.
It then filters, sorts, groups and joins them.

- The whole library is one file, `df.h`.
- It needs only C11 and the standard library.
- It aims for low memory use and plain C code.

## Where to start

| You want to | Read |
|---|---|
| Run your first program | [Get started](get-started.md) |
| Learn the C parts you need | [The C you need](c-basics.md) |
| Follow a full example | [Tutorial](tutorial.md) |
| Do one task | [Recipes](recipes-explore.md) |
| Move from pandas or polars | [From pandas and polars](from-pandas.md) |
| Fix a problem | [Troubleshooting](troubleshooting.md) |
| Find one function | [All functions](reference.md) |

## Example

```c
{{#include ../examples/get-started-first-program.c}}
```

Output:

```text
{{#include ../examples/get-started-first-program.out}}
```
