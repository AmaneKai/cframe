# df_join_on

## NAME

`df_join_on` - matches rows on several key columns

## SYNOPSIS

```c
#include "df.h"

df_t *df_join_on(const df_t *left, const df_t *right, keys, df_join_how how)
```

## DESCRIPTION

`df_join_on` matches rows on several key columns.

| Argument | Meaning |
|---|---|
| `left` | The first table. |
| `right` | The second table. |
| `keys` | Key columns, written with `DF_COLS`. |
| `how` | `DF_JOIN_INNER` or `DF_JOIN_LEFT`. |

## RETURN VALUE

A new dataframe that you free.

## ERRORS

A key is missing or its types differ: `NULL`. Then `df_error` gives the message.

## EXAMPLES

```c
{{#include ../../examples/join-df_join_on.c}}
```

Output:

```text
{{#include ../../examples/join-df_join_on.out}}
```

## SEE ALSO

[`df_join`](df_join.md), [Join](../join.md)
