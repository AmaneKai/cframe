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
`DF_JOIN_INNER` keeps matched rows only. `DF_JOIN_LEFT` keeps every left row.
A null key never matches. A right column with a taken name gets `_right`.

| Argument | Meaning |
|---|---|
| `left` | The first table. |
| `right` | The second table. |
| `key` | A column in both. |
| `how` | `DF_JOIN_INNER` or `DF_JOIN_LEFT`. |

## RETURN VALUE

A new dataframe that you free.

## ERRORS

The key is missing or its types differ: `NULL`. Then `df_error` gives the message.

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
