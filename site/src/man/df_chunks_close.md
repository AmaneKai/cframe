# df_chunks_close

## NAME

`df_chunks_close` - closes a reader and frees it

## SYNOPSIS

```c
#include "df.h"

void df_chunks_close(df_chunks *it)
```

## DESCRIPTION

`df_chunks_close` closes a reader and frees it.
Parts that you took stay valid.

| Argument | Meaning |
|---|---|
| `it` | The reader from `df_chunks_csv` or `df_chunks_parquet`. |

## RETURN VALUE

Nothing.

## ERRORS

This function does not report errors.

## EXAMPLES

```c
{{#include ../../examples/large-files-df_chunks_close.c}}
```

Output:

```text
{{#include ../../examples/large-files-df_chunks_close.out}}
```

## SEE ALSO

[`df_chunks_csv`](df_chunks_csv.md), [`df_chunks_parquet`](df_chunks_parquet.md), [`df_chunks_next`](df_chunks_next.md), [`df_chunks_ok`](df_chunks_ok.md), [`df_chunks_skipped`](df_chunks_skipped.md), [Large files](../large-files.md)
