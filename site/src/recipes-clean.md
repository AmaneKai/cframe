# Recipes: clean

These recipes repair common problems in data.

## Count the nulls in every column

Visit the columns by position.

```c
{{#include ../examples/recipes-clean-Count-the-nulls-in-every-column.c}}
```

Output:

```text
{{#include ../examples/recipes-clean-Count-the-nulls-in-every-column.out}}
```

## Fill nulls with the median

Compute the median, then fill.

```c
{{#include ../examples/recipes-clean-Fill-nulls-with-the-median.c}}
```

Output:

```text
{{#include ../examples/recipes-clean-Fill-nulls-with-the-median.out}}
```

## Turn a marker value into null

Some files write `-1` or `999` for a missing value.

```c
{{#include ../examples/recipes-clean-Turn-a-marker-value-into-null.c}}
```

Output:

```text
{{#include ../examples/recipes-clean-Turn-a-marker-value-into-null.out}}
```

## Keep rows that match text

`strstr` finds text inside a string.

```c
{{#include ../examples/recipes-clean-Keep-rows-that-match-text.c}}
```

Output:

```text
{{#include ../examples/recipes-clean-Keep-rows-that-match-text.out}}
```

## Replace text

Use `df_set` to give a row new text.

```c
{{#include ../examples/recipes-clean-Replace-text.c}}
```

Output:

```text
{{#include ../examples/recipes-clean-Replace-text.out}}
```

## Remove outliers

Keep the values inside two quantiles.

```c
{{#include ../examples/recipes-clean-Remove-outliers.c}}
```

Output:

```text
{{#include ../examples/recipes-clean-Remove-outliers.out}}
```
