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

static inline bool df__is_int_size(size_t esz)
{
    return esz == 1 || esz == 2 || esz == 4 || esz == 8;
}

static inline uint64_t df__load_u64(const void *p, size_t esz)
{
    switch (esz) {
        case 1:  return *(const uint8_t  *)p;
        case 2:  return *(const uint16_t *)p;
        case 4:  return *(const uint32_t *)p;
        default: return *(const uint64_t *)p;
    }
}

static inline int64_t df__load_i64(const void *p, size_t esz)
{
    switch (esz) {
        case 1:  return *(const int8_t  *)p;
        case 2:  return *(const int16_t *)p;
        case 4:  return *(const int32_t *)p;
        default: return *(const int64_t *)p;
    }
}

static inline double df__load_f64(const void *p, size_t esz)
{
    return esz == 4 ? (double)*(const float *)p : *(const double *)p;
}

#endif  /* DF_INTERNAL_H */
