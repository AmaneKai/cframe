# Tutorial: a sales report

This tutorial takes one file of orders and makes a report.
Each step adds a few lines to the step before it.

## Step 1: load the file

The program first writes a small file, so you can run it anywhere.
Then it reads the file. The `date` column becomes a real date.

```c
{{#include ../examples/tutorial-Step-1-load-the-file.c}}
```

Output:

```text
{{#include ../examples/tutorial-Step-1-load-the-file.out}}
```

## Step 2: look at the data

Look before you change anything. `df_describe` counts the nulls in each column.

```c
{{#include ../examples/tutorial-Step-2-look-at-the-data.c}}
```

Output:

```text
{{#include ../examples/tutorial-Step-2-look-at-the-data.out}}
```

## Step 3: clean it

The file has three problems. One city has an extra space.
City names use different capital letters. One quantity is missing.

```c
{{#include ../examples/tutorial-Step-3-clean-it.c}}
```

Output:

```text
{{#include ../examples/tutorial-Step-3-clean-it.out}}
```

## Step 4: add a column

`df_derive` computes the total of each order.

```c
{{#include ../examples/tutorial-Step-4-add-a-column.c}}
```

Output:

```text
{{#include ../examples/tutorial-Step-4-add-a-column.out}}
```

## Step 5: group and sort

Group by city. Count the orders and add the totals. Put the largest city first.

```c
{{#include ../examples/tutorial-Step-5-group-and-sort.c}}
```

Output:

```text
{{#include ../examples/tutorial-Step-5-group-and-sort.out}}
```

## Step 6: save the report

Write the report to a new file. Always check the result.

```c
{{#include ../examples/tutorial-Step-6-save-the-report.c}}
```

Output:

```text
{{#include ../examples/tutorial-Step-6-save-the-report.out}}
```
