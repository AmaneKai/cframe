#include <stdio.h>
#include <stdlib.h>

static long blocks = 0;
static void *my_malloc(size_t n)            { blocks++; return malloc(n); }
static void *my_calloc(size_t n, size_t sz) { blocks++; return calloc(n, sz); }
static void *my_realloc(void *p, size_t n)  { if (!p) blocks++; return realloc(p, n); }
static void  my_free(void *p)               { if (p) blocks--; free(p); }

#define DF_MALLOC(sz)      my_malloc(sz)
#define DF_CALLOC(n, sz)   my_calloc((n), (sz))
#define DF_REALLOC(p, sz)  my_realloc((p), (sz))
#define DF_FREE(p)         my_free(p)
#define DF_IMPLEMENTATION
#include "df.h"

int main(void)
{
    df_t *df = df_from(df_series("x", int, 1, 2, 3));
    printf("version %s\n", DF_VERSION);
    printf("in use: %ld blocks\n", blocks);
    df_free(df);
    printf("after df_free: %ld blocks\n", blocks);
    return 0;
}
