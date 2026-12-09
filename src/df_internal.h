#ifndef DF_INTERNAL_H
#define DF_INTERNAL_H

#include "df_api.h"
#include <stdlib.h>
#include <string.h>
#include <stddef.h>
#include <stdio.h>
#include <stdarg.h>

#ifndef DF_MALLOC
    #define DF_MALLOC(sz)       malloc(sz)
    #define DF_REALLOC(p, sz)   realloc((p), (sz))
    #define DF_CALLOC(n, sz)    calloc((n), (sz))
    #define DF_FREE(p)          free(p)
#endif /* DF_MALLOC */

static inline char *df__strdup(const char *s)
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

/* A copy of the first n bytes of s, with a terminating NUL. */
static inline char *df__str_new_n(const char *s, size_t n)
{
    df__str *p = (df__str *)DF_MALLOC(offsetof(df__str, text) + n + 1);
    if (!p) return NULL;
    p->refs = 1;
    memcpy(p->text, s, n);
    p->text[n] = '\0';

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

static inline size_t df__grow_cap(size_t cap, size_t needed, size_t initial_cap)
{
    size_t next = cap ? cap : initial_cap;
    while (next < needed) {
        if (next > SIZE_MAX / 2)
            return needed;
        next *= 2;
    }
    return next;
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

#define DF__US_DAY 86400000000LL

static inline int64_t df__floor_div(int64_t a, int64_t b)
{
    int64_t q = a / b;
    return (a % b < 0) ? q - 1 : q;
}

/* Store a value in 1, 2, 4 or 8 bytes. df__load_i64 is its twin. */
static inline void df__store_i64(void *p, size_t esz, int64_t v)
{
    switch (esz) {
        case 1:  *(int8_t  *)p = (int8_t)v;  break;
        case 2:  *(int16_t *)p = (int16_t)v; break;
        case 4:  *(int32_t *)p = (int32_t)v; break;
        default: *(int64_t *)p = v;          break;
    }
}

/* The type of column that holds a date (1) or a datetime (2). */
static inline uint8_t df__time_kind_of(df_type type)
{
    return type == DF_T_DATE ? 1 : type == DF_T_DATETIME ? 2 : 0;
}

/* The calendar date of a day count since 1970-01-01. */
static inline void df__civil_days(int64_t days, long long *y_out, unsigned *m_out, unsigned *d_out)
{
    int64_t z = days + 719468;
    int64_t era = (z >= 0 ? z : z - 146096) / 146097;
    unsigned doe = (unsigned)(z - era * 146097);
    unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    unsigned mp = (5 * doy + 2) / 153;
    unsigned m = mp < 10 ? mp + 3 : mp - 9;

    *y_out = (long long)(era * 400 + yoe + (m <= 2));
    *m_out = m;
    *d_out = doy - (153 * mp + 2) / 5 + 1;
}

/* Write a date (kind 1, in days) or a datetime (kind 2, in microseconds). A
 * datetime shows its fraction of a second only if it has one. */
static inline void df__format_time(char *buf, size_t cap, int64_t v, int kind)
{
    int64_t days = v, rest = 0;
    long long y;
    unsigned m, d;
    if (kind == 2) {
        days = df__floor_div(v, DF__US_DAY);
        rest = v - days * DF__US_DAY;
    }
    df__civil_days(days, &y, &m, &d);

    if (kind != 2) {
        snprintf(buf, cap, "%04lld-%02u-%02u", y, m, d);
        return;
    }

    int64_t secs = rest / 1000000, micro = rest % 1000000;
    int n = snprintf(buf, cap, "%04lld-%02u-%02u %02u:%02u:%02u", y, m, d,
                     (unsigned)(secs / 3600), (unsigned)(secs / 60 % 60), (unsigned)(secs % 60));
    if (micro && n > 0 && (size_t)n + 8 <= cap) {
        char frac[16];
        snprintf(frac, sizeof(frac), ".%06u", (unsigned)(micro % 1000000));
        size_t len = 7;
        while (frac[len - 1] == '0')
            len--;
        memcpy(buf + n, frac, len);
        buf[n + (int)len] = '\0';
    }
}

/* Digit grouping applies to float columns, so that years and IDs stay whole,
 * or to exactly the columns that the caller names. */
static inline bool df__groups_digits(const void *col, const char *const *names)
{
    const df_col_hdr *h = df__hdr(col);
    if (h->own_ptrs || h->time_kind || h->type == DF_T_BOOL || h->type == DF_T_OTHER)
        return false;
    if (!names)
        return h->is_flt;
    for (; *names; names++) {
        if (h->name && strcmp(h->name, *names) == 0)
            return true;
    }
    return false;
}

/* Put sep between groups of three digits of the whole part of a number. */
static inline void df__group_digits(char *buf, size_t cap, char sep)
{
    size_t first = buf[0] == '-' ? 1 : 0, end = first;
    while (buf[end] >= '0' && buf[end] <= '9')
        end++;
    if (!sep || end - first <= 3)
        return;

    size_t len = strlen(buf), extra = (end - first - 1) / 3;
    if (len + extra + 1 > cap)
        return;

    memmove(buf + end + extra, buf + end, len - end + 1);
    size_t from = end, to = end + extra, run = 0;
    while (from > first) {
        buf[--to] = buf[--from];
        if (++run % 3 == 0 && from > first)
            buf[--to] = sep;
    }
}

/* A float with a chosen number of decimals: places < 0 means none. Very large
 * values keep the short exponent form. */
static inline void df__format_fixed(char *buf, size_t cap, double v, int places, char sep)
{
    if (!(v - v == 0) || v >= 1e15 || v <= -1e15) {
        snprintf(buf, cap, "%.6g", v);
        return;
    }
    places = places < 0 ? 0 : places > 17 ? 17 : places;
    snprintf(buf, cap, "%.*f", places, v);
    df__group_digits(buf, cap, sep);
}

#endif  /* DF_INTERNAL_H */
