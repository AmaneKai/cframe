# Recipes: combine

These recipes join tables and split work between them.

## Stack two tables

Use `df_append`. The names and types must match.

```c
{{#include ../examples/recipes-combine-Stack-two-tables.c}}
```

Output:

```text
{{#include ../examples/recipes-combine-Stack-two-tables.out}}
```

## Find rows with no match

An anti join keeps the left rows that have no match.

```c
{{#include ../examples/recipes-combine-Find-rows-with-no-match.c}}
```

Output:

```text
{{#include ../examples/recipes-combine-Find-rows-with-no-match.out}}
```

## Group, then join the result back

Add the team average to every row.

```c
{{#include ../examples/recipes-combine-Group-then-join-the-result-back.c}}
```

Output:

```text
{{#include ../examples/recipes-combine-Group-then-join-the-result-back.out}}
```

## Pass a table to your own function

Pass the pointer. The function can read it and change it.

```c
{{#include ../examples/recipes-combine-Pass-a-table-to-your-own-function.c}}
```

Output:

```text
{{#include ../examples/recipes-combine-Pass-a-table-to-your-own-function.out}}
```

## Free the steps of a report

`df_summarize` and `df_join` return new dataframes. You free each one.

- Set every result to `NULL` first.
- Check each step, and jump to one cleanup label.
- Free everything there. `df_free(NULL)` does nothing.

Check after each step, not only at the end.
A later call on `NULL` replaces the message in `df_error`.

```c
{{#include ../examples/recipes-combine-Free-the-steps-of-a-report.c}}
```

Output:

```text
{{#include ../examples/recipes-combine-Free-the-steps-of-a-report.out}}
```
