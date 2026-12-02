#ifndef DF_INTERNAL_H
#define DF_INTERNAL_H

#include "df_api.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#ifndef DF_PRIV
    # define DF_PRIV
#endif

#ifndef DF_MALLOC 
    #define DF_MALLOC(sz)       malloc(sz)
    #define DF_REALLOC(p, sz)   realloc((p), (sz))
    #define DF_CALLOC(n, sz)    calloc((n), (sz))
    #define DF_FREE(p)          free(p)
#endif /* DF_MALLOC */

DF_PRIV char *df__strdup(const char *s) 
{
    if (!s) return NULL;
    size_t n = strlen(s) + 1;

    char *copy = (char *)DF_MALLOC(n);
    if (copy) memcpy(copy, s, n);

    return copy;
} 

#endif  /* DF_INTERNAL_H */
