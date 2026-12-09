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
| `how` | A kind of join from the table below. |

| Kind | Keeps | Columns |
|---|---|---|
| `DF_JOIN_INNER` | Rows that match. | Both sides. |
| `DF_JOIN_LEFT` | Every left row. | Both sides. |
| `DF_JOIN_RIGHT` | Every right row, in right order. | Both sides. |
| `DF_JOIN_OUTER` | Every row of both sides. | Both sides. |
| `DF_JOIN_SEMI` | Left rows that have a match. | Left only. |
| `DF_JOIN_ANTI` | Left rows that have no match. | Left only. |

In a right or outer join, a row with no left side takes its key from the right.

## RETURN VALUE

A new dataframe that you free.

## ERRORS

A key is missing, repeated or has different types, or a right key does not fit: `NULL`. Then `df_error` gives the message.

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
