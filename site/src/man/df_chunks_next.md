# df_chunks_next

## NAME

`df_chunks_next` - returns the next part of a file

## SYNOPSIS

```c
#include "df.h"

df_t *df_chunks_next(df_chunks *it)
```

## DESCRIPTION

`df_chunks_next` returns the next part of a file.
You free each part.
It returns `NULL` at the end, and also after a failure.
Check `df_chunks_ok` after the loop.

| Argument | Meaning |
|---|---|
| `it` | The reader from `df_chunks_csv` or `df_chunks_parquet`. |

## RETURN VALUE

A dataframe, or `NULL`.

## ERRORS

The file is wrong: `NULL`. Then `df_error` gives the message.

## EXAMPLES

```c
{{#include ../../examples/large-files-df_chunks_next.c}}
```

Output:

```text
{{#include ../../examples/large-files-df_chunks_next.out}}
```

## SEE ALSO

[`df_chunks_csv`](df_chunks_csv.md), [`df_chunks_parquet`](df_chunks_parquet.md), [`df_chunks_ok`](df_chunks_ok.md), [`df_chunks_skipped`](df_chunks_skipped.md), [`df_chunks_close`](df_chunks_close.md), [Large files](../large-files.md)
