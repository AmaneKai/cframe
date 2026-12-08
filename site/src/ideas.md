# Core ideas

Four ideas explain most of the library. Read them before the reference.

## A column is a C array

`df_col` gives you a typed pointer. You read a value with `col[i]`.
CFrames keeps the length and the missing values in a hidden header before element 0.

You can use normal C loops on a column.

```c
{{#include ../examples/ideas-columns.c}}
```

Output:

```text
{{#include ../examples/ideas-columns.out}}
```

## Nulls

A null is a missing value. A null row reads as `0` or `NULL`.

> **Warning:** test `df_is_null` before you use a value. Otherwise a null looks like zero.

The second filter keeps the null row out.

```c
{{#include ../examples/ideas-nulls.c}}
```

Output:

```text
{{#include ../examples/ideas-nulls.out}}
```

## Errors

A function that fails returns `false` or `NULL`. `df_error` tells you why.
A function that changes a dataframe also marks it. `df_ok` reads that mark.

Run several steps, then check once.

```c
{{#include ../examples/ideas-errors.c}}
```

Output:

```text
{{#include ../examples/ideas-errors.out}}
```

## Memory

| Object | Who frees it |
|---|---|
| A dataframe | You, with `df_free`. |
| A column inside a dataframe | The dataframe. |
| A column outside a dataframe | You, with `df_col_free`. |
| The result of `df_read`, `df_clone`, `df_join` or `df_summarize` | You, with `df_free`. |
