# df_chunks_ok

## NAME

`df_chunks_ok` - tells whether reading in parts worked

## SYNOPSIS

```c
#include "df.h"

bool df_chunks_ok(const df_chunks *it)
```

## DESCRIPTION

`df_chunks_ok` tells whether reading in parts worked.

| Argument | Meaning |
|---|---|
| `it` | The reader from `df_chunks_csv` or `df_chunks_parquet`. |

## RETURN VALUE

`false` after a failure.

## ERRORS

This function does not report errors.

## EXAMPLES

```c
{{#include ../../examples/large-files-df_chunks_ok.c}}
```

Output:

```text
{{#include ../../examples/large-files-df_chunks_ok.out}}
```

## SEE ALSO

[`df_chunks_csv`](df_chunks_csv.md), [`df_chunks_parquet`](df_chunks_parquet.md), [`df_chunks_next`](df_chunks_next.md), [`df_chunks_skipped`](df_chunks_skipped.md), [`df_chunks_close`](df_chunks_close.md), [Large files](../large-files.md)
