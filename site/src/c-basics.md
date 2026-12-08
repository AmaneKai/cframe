# The C you need

You can use CFrames with a small part of C. This page shows that part.

## Build and run

1. Put `df.h` and `main.c` in the same folder.
1. Open a terminal in that folder.
1. Compile the program.
1. Run the program.

```sh
cc -std=c11 -I. main.c -o main
./main
```

On Windows, use the Developer Command Prompt of Visual Studio.

```sh
cl /std:c11 /Zc:preprocessor /I. main.c
main.exe
```

## Words you meet

| Word | Meaning |
|---|---|
| `df_t *` | A pointer to a dataframe. A pointer holds the address of an object. |
| `double *` | A column of decimal numbers. |
| `int64_t *` | A column of whole numbers. |
| `char **` | A column of strings. |
| `size_t` | A type for counts and row numbers. |
| `NULL` | A pointer that points to nothing. A failed function often returns it. |

## Print values

`printf` needs a code that matches the type of each value.

| Type | Code |
|---|---|
| `int` | `%d` |
| `int64_t` | `%lld`, with `(long long)` before the value |
| `size_t` | `%zu` |
| `double` | `%f` or `%g` |
| `char *` | `%s` |

## Print each type

This program prints one value of each common type.

```c
{{#include ../examples/c-basics-Print-each-type.c}}
```

Output:

```text
{{#include ../examples/c-basics-Print-each-type.out}}
```

## Loop over a table

A loop visits one row at a time. Row numbers start at 0.

```c
{{#include ../examples/c-basics-Loop-over-a-table.c}}
```

Output:

```text
{{#include ../examples/c-basics-Loop-over-a-table.out}}
```
