# DF_NULL

## NAME

`DF_NULL` - marks a missing value in `df_series`, `df_push` and `df_set`

## SYNOPSIS

```c
#include "df.h"

#define DF_NULL
```

## DESCRIPTION

`DF_NULL` marks a missing value in `df_series`, `df_push` and `df_set`.
Write it as the whole value. CFrames refuses it inside an expression, such as a ternary.

## RETURN VALUE

A missing value.

## ERRORS

This function does not report errors.

## CAVEATS

Do not write eight zeros as real data. CFrames reads them as `DF_NULL`.

## EXAMPLES

```c
{{#include ../../examples/make-DF_NULL.c}}
```

Output:

```text
{{#include ../../examples/make-DF_NULL.out}}
```

## SEE ALSO

[`df_new`](df_new.md), [`df_free`](df_free.md), [`df_clone`](df_clone.md), [`df_series`](df_series.md), [`df_from`](df_from.md), [`df_push`](df_push.md), [`df_push_null`](df_push_null.md), [`df_col_free`](df_col_free.md), [Make and free](../make.md)
