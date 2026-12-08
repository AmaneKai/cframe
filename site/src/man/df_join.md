# df_join

## NAME

`df_join` - matches rows with the same key

## SYNOPSIS

```c
#include "df.h"

df_t *df_join(const df_t *left, const df_t *right, const char *key, df_join_how how)
```

## DESCRIPTION

`df_join` matches rows with the same key. It returns `NULL` on failure.
`how` chooses which rows you keep.
A null key never matches. A right column with a taken name gets `_right`.

| Argument | Meaning |
|---|---|
| `left` | The first table. |
| `right` | The second table. |
| `key` | A column in both. |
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

The key is missing or its types differ, or a right key does not fit: `NULL`. Then `df_error` gives the message.

## EXAMPLES

```c
{{#include ../../examples/join-df_join.c}}
```

Output:

```text
{{#include ../../examples/join-df_join.out}}
```

## SEE ALSO

[`df_join_on`](df_join_on.md), [Join](../join.md)
