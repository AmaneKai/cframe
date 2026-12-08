# Recipes: combine

These recipes join tables and split work between them.

## Stack two tables

CFrames has no function for this. Copy the values into new columns.

```c
{{#include ../examples/recipes-combine-Stack-two-tables.c}}
```

Output:

```text
{{#include ../examples/recipes-combine-Stack-two-tables.out}}
```

## Find rows with no match

Join to the left. A null in a right column shows that the row has no match.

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
