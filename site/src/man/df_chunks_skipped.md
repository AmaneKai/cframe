# df_chunks_skipped

## NAME

`df_chunks_skipped` - returns how many row groups were not read

## SYNOPSIS

```c
#include "df.h"

size_t df_chunks_skipped(const df_chunks *it)
```

## DESCRIPTION

`df_chunks_skipped` returns how many row groups were not read.
The `where` option rules them out from their smallest and largest values.
The result is 0 for CSV.

| Argument | Meaning |
|---|---|
| `it` | The reader from `df_chunks_csv` or `df_chunks_parquet`. |

## RETURN VALUE

A count.

## ERRORS

This function does not report errors.

## EXAMPLES

```c
{{#include ../../examples/large-files-df_chunks_skipped.c}}
```

Output:

```text
{{#include ../../examples/large-files-df_chunks_skipped.out}}
```

## SEE ALSO

[`df_chunks_csv`](df_chunks_csv.md), [`df_chunks_parquet`](df_chunks_parquet.md), [`df_chunks_next`](df_chunks_next.md), [`df_chunks_ok`](df_chunks_ok.md), [`df_chunks_close`](df_chunks_close.md), [Large files](../large-files.md)
