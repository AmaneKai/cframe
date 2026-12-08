# Troubleshooting

Find your problem below. Then apply the fix.

## The program does not build

| Message contains | Cause | Fix |
|---|---|---|
| `undefined symbols` or `undefined reference` to `df_new` | No file has the function bodies. | Add `#define DF_IMPLEMENTATION` to one file. |
| `duplicate symbol` or `multiple definition` | Two files have the define. | Remove the define from one file. |
| `df.h` not found | The compiler cannot see the file. | Add `-I.` or copy `df.h` next to your file. |
| `_Generic` errors with MSVC | MSVC runs in an old mode. | Add `/std:c11 /Zc:preprocessor`. |

## The program stops or crashes

| What you see | Cause | Fix |
|---|---|---|
| A crash right after `df_col` | The result was `NULL`. | Check the pointer. Print `df_error()`. |
| `Assertion failed` for a push | The column belongs to a dataframe. | Push all values before `df_add`. |
| A crash in `df_free` after you assigned a string | You wrote `name[0] = "x"`. | Use `df_set`. |
| A strange value after `df_shrink` or `df_groupby` | An old column pointer. | Call `df_col` again. |

## The column pointer is NULL

`df_error` names the real type.

```c
{{#include ../examples/troubleshooting-The-column-pointer-is-NULL.c}}
```

Output:

```text
{{#include ../examples/troubleshooting-The-column-pointer-is-NULL.out}}
```

## The file does not load

The message says what is wrong, and in which row.

```c
{{#include ../examples/troubleshooting-The-file-does-not-load.c}}
```

Output:

```text
{{#include ../examples/troubleshooting-The-file-does-not-load.out}}
```

## A column of numbers loads as text

One value in the column is not a number. Set the type to find that value.

```c
{{#include ../examples/troubleshooting-A-column-of-numbers-loads-as-text.c}}
```

Output:

```text
{{#include ../examples/troubleshooting-A-column-of-numbers-loads-as-text.out}}
```

## Two tables do not join

The key must have the same kind of type on both sides.

```c
{{#include ../examples/troubleshooting-Two-tables-do-not-join.c}}
```

Output:

```text
{{#include ../examples/troubleshooting-Two-tables-do-not-join.out}}
```
