# Get started

CFrames is a dataframe library for C. A dataframe is a table with named columns.
The whole library is one file, `df.h`. This page gets your first program running.

## Install

1. Copy `df.h` into your project folder.
1. Choose one `.c` file. Add `#define DF_IMPLEMENTATION` before `#include "df.h"` in that file.
1. Include `df.h` without the define in your other files.
1. Compile with a C11 compiler.

```sh
cc -std=c11 -I. main.c -o main
```

| Compiler | Flags |
|---|---|
| GCC, Clang | `-std=c11` |
| MSVC | `/std:c11 /Zc:preprocessor` |

> **Warning:** define `DF_IMPLEMENTATION` in one file only. Two definitions cause link errors.

## Your first program

This program makes a table, keeps some rows, and prints the result.

```c
{{#include ../examples/get-started-first-program.c}}
```

Output:

```text
{{#include ../examples/get-started-first-program.out}}
```
