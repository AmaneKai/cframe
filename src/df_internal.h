#ifndef DF_INTERNAL_H
#define DF_INTERNAL_H

#include "df_api.h"
#include <stdlib.h>
#include <string.h>
#include <stddef.h>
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

/* The strings of a column carry a reference count, so equal values can share
 * one copy. A string never changes after it is made. */
/* Two tables can share a string across threads, so the count is atomic. */
#if defined(_MSC_VER)
#  include <intrin.h>
#  if defined(_WIN64)
typedef volatile long long df__refs;
#    define DF__REF_UP(r)   ((void)_InterlockedIncrement64(r))
#    define DF__REF_DOWN(r) (_InterlockedDecrement64(r) == 0)
#  else
typedef volatile long df__refs;
#    define DF__REF_UP(r)   ((void)_InterlockedIncrement(r))
#    define DF__REF_DOWN(r) (_InterlockedDecrement(r) == 0)
#  endif
#else
#  if !defined(__STDC_NO_ATOMICS__)
#    include <stdatomic.h>
typedef atomic_size_t df__refs;
#  else
typedef size_t df__refs;
#  endif
#  define DF__REF_UP(r)   ((void)(*(r))++)
#  define DF__REF_DOWN(r) (--(*(r)) == 0)
#endif

typedef struct {
    df__refs refs;
    char     text[];
} df__str;

#define DF__STR_HDR(s) ((df__str *)((s) - offsetof(df__str, text)))

static inline char *df__str_new(const char *s)
{
    if (!s) return NULL;
    size_t n = strlen(s) + 1;

    df__str *p = (df__str *)DF_MALLOC(offsetof(df__str, text) + n);
    if (!p) return NULL;
    p->refs = 1;
    memcpy(p->text, s, n);

    return p->text;
}

static inline char *df__str_retain(char *s)
{
    if (s) DF__REF_UP(&DF__STR_HDR(s)->refs);
    return s;
}

static inline void df__str_release(char *s)
{
    if (s && DF__REF_DOWN(&DF__STR_HDR(s)->refs))
        DF_FREE(DF__STR_HDR(s));
}

/* A temporary set of the strings in one column, to find repeats. */
typedef struct {
    char **slots;
    size_t cap;
    size_t count;
    size_t seen;
    bool   off;     /* too many different strings: not worth the memory */
} df__pool;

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

/* Split seconds since 1970 into days (rounded down), seconds of that day,
 * and the calendar date. */
static inline void df__civil(int64_t secs, int64_t *days_out, int64_t *rest_out,
                             long long *y_out, unsigned *m_out, unsigned *d_out)
{
    int64_t days = secs / 86400, rest = secs % 86400;
    if (rest < 0) { rest += 86400; days--; }

    int64_t z = days + 719468;
    int64_t era = (z >= 0 ? z : z - 146096) / 146097;
    unsigned doe = (unsigned)(z - era * 146097);
    unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    unsigned mp = (5 * doy + 2) / 153;
    unsigned m = mp < 10 ? mp + 3 : mp - 9;

    *days_out = days;
    *rest_out = rest;
    *y_out = (long long)(era * 400 + yoe + (m <= 2));
    *m_out = m;
    *d_out = doy - (153 * mp + 2) / 5 + 1;
}

/* Write seconds since 1970 as a date (kind 1) or a date and time (kind 2). */
static inline void df__format_time(char *buf, size_t cap, int64_t secs, int kind)
{
    int64_t days, rest;
    long long y;
    unsigned m, d;
    df__civil(secs, &days, &rest, &y, &m, &d);

    if (kind == 1)
        snprintf(buf, cap, "%04lld-%02u-%02u", y, m, d);
    else
        snprintf(buf, cap, "%04lld-%02u-%02u %02u:%02u:%02u", y, m, d,
                 (unsigned)(rest / 3600), (unsigned)(rest / 60 % 60), (unsigned)(rest % 60));
}

#endif  /* DF_INTERNAL_H */
