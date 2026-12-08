# Recipes: explore

Each recipe is a complete program for one task.

## Count each value

Group by the column and count. This is `value_counts` in pandas.

```c
{{#include ../examples/recipes-explore-Count-each-value.c}}
```

Output:

```text
{{#include ../examples/recipes-explore-Count-each-value.out}}
```

## List the unique values

Group by the column, then keep only that column.

```c
{{#include ../examples/recipes-explore-List-the-unique-values.c}}
```

Output:

```text
{{#include ../examples/recipes-explore-List-the-unique-values.out}}
```

## Remove duplicate rows

Group by every column that makes a row unique.

```c
{{#include ../examples/recipes-explore-Remove-duplicate-rows.c}}
```

Output:

```text
{{#include ../examples/recipes-explore-Remove-duplicate-rows.out}}
```

## Top rows by a column

Sort, then keep the first rows.

```c
{{#include ../examples/recipes-explore-Top-rows-by-a-column.c}}
```

Output:

```text
{{#include ../examples/recipes-explore-Top-rows-by-a-column.out}}
```

## Best row of each group

Sort by score. Then keep the first row that you see for each team.

```c
{{#include ../examples/recipes-explore-Best-row-of-each-group.c}}
```

Output:

```text
{{#include ../examples/recipes-explore-Best-row-of-each-group.out}}
```

## Share of the total

Compute the sum first. Then divide each row by it.

```c
{{#include ../examples/recipes-explore-Share-of-the-total.c}}
```

Output:

```text
{{#include ../examples/recipes-explore-Share-of-the-total.out}}
```

## Running total

Keep a sum while you visit the rows.

```c
{{#include ../examples/recipes-explore-Running-total.c}}
```

Output:

```text
{{#include ../examples/recipes-explore-Running-total.out}}
```

## Put values in classes

Use a condition to choose a text for each row.

```c
{{#include ../examples/recipes-explore-Put-values-in-classes.c}}
```

Output:

```text
{{#include ../examples/recipes-explore-Put-values-in-classes.out}}
```
