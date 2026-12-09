#include "df_api.h"
#include "df_internal.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum {
    DF__SELECT_SMALL_RANGE = 16,
    DF__SELECT_MAX_ROUNDS  = 128,
    DF__HASH_MIN_CAP       = 16,
    DF__PAIRS_INIT_CAP     = 64,
    DF__GROUP_INIT_CAP     = 1024,
    DF__BATCH              = 2048,
};

static bool df__col_is_num(const void *col)
{
    if (!col) 
        return false;

    const df_col_hdr *h = df__hdr(col);
    if (h->own_ptrs || h->type == DF_T_OTHER) 
        return false;

    return h->is_flt || df__is_int_size(h->elem_size);
}

static double df__col_val_f64(const void *col, size_t r)
{
    const df_col_hdr *h = df__hdr(col);
    const char *p = (const char *)col + r * h->elem_size;
    if (h->is_flt) 
        return df__load_f64(p, h->elem_size);
    if (h->is_uns) 
        return (double)df__load_u64(p, h->elem_size);

    return (double)df__load_i64(p, h->elem_size);
}

static double df__sqrt(double x)
{
    if (x <= 0.0) 
        return x == 0.0 ? 0.0 : (double)NAN;
    if (x != x || (x - x) != 0.0) 
        return x;

    bool sub = x < 2.2250738585072014e-308;
    if (sub)
        x *= 18014398509481984.0;   /* 2^54: lift subnormals into normal range */

    uint64_t b;
    memcpy(&b, &x, 8);
    b = (b >> 1) + (0x3FF0000000000000ULL >> 1);
    double g;
    memcpy(&g, &b, 8);

    for (int i = 0; i < 8; i++)
        g = 0.5 * (g + x / g);

    return sub ? g / 134217728.0 : g;
}

/* A double column or an int64_t column with no nulls: a plain array, so the loops below
 * can skip the per-row null test and the width switch. NULL for any other column. */
static const double *df__plain_f64(const void *col)
{
    const df_col_hdr *h = df__hdr(col);
    return h->is_flt && h->elem_size == sizeof(double) && h->null_count == 0
         ? (const double *)col : NULL;
}

static const int64_t *df__plain_i64(const void *col)
{
    const df_col_hdr *h = df__hdr(col);
    return !h->is_flt && !h->is_uns && h->type != DF_T_OTHER
        && h->elem_size == sizeof(int64_t) && h->null_count == 0
         ? (const int64_t *)col : NULL;
}

/* The sum of the numbers in a plain array, and how many there are. It adds in four
 * separate sums, so the additions do not wait on each other. */
static double df__sum_plain(const double *v, size_t len, size_t *count)
{
    double s0 = 0.0, s1 = 0.0, s2 = 0.0, s3 = 0.0;
    size_t n = 0, r = 0;

    for (; r + 4 <= len; r += 4) {
        bool k0 = v[r] == v[r], k1 = v[r + 1] == v[r + 1];
        bool k2 = v[r + 2] == v[r + 2], k3 = v[r + 3] == v[r + 3];
        s0 += k0 ? v[r] : 0.0;
        s1 += k1 ? v[r + 1] : 0.0;
        s2 += k2 ? v[r + 2] : 0.0;
        s3 += k3 ? v[r + 3] : 0.0;
        n += (size_t)k0 + (size_t)k1 + (size_t)k2 + (size_t)k3;
    }
    for (; r < len; r++) {
        if (v[r] == v[r]) {
            s0 += v[r];
            n++;
        }
    }

    *count = n;
    return (s0 + s1) + (s2 + s3);
}

static double df__col_sum_f64(const void *col)
{
    if (!df__col_is_num(col))
        return 0.0;

    double sum = 0.0;
    size_t len = df_len(col);
    const double *plain = df__plain_f64(col);
    if (plain) {
        size_t n = 0;
        return df__sum_plain(plain, len, &n);
    }

    for (size_t r = 0; r < len; r++) {
        if (df_is_null(col, r))
            continue;

        double v = df__col_val_f64(col, r);
        if (v == v)
            sum += v;
    }

    return sum;
}

static double df__col_mean_f64(const void *col)
{
    if (!df__col_is_num(col))
        return (double)NAN;

    double sum = 0.0;
    size_t n = 0, len = df_len(col);
    const double *plain = df__plain_f64(col);
    if (plain)
        sum = df__sum_plain(plain, len, &n);
    for (size_t r = 0; !plain && r < len; r++) {
        if (df_is_null(col, r)) 
            continue;

        double v = df__col_val_f64(col, r);
        if (v != v)
            continue;

        sum += v;
        n++;
    }

    return n > 0 ? sum / (double)n : (double)NAN;
}

static double df__col_min_f64(const void *col)
{
    if (!df__col_is_num(col))
        return (double)NAN;

    double best = 0.0;
    bool found = false;
    size_t len = df_len(col);
    const double *plain = df__plain_f64(col);
    for (size_t r = 0; plain && r < len; r++) {
        if (plain[r] == plain[r] && (!found || plain[r] < best)) {
            best = plain[r];
            found = true;
        }
    }
    if (plain)
        return found ? best : (double)NAN;

    for (size_t r = 0; r < len; r++) {
        if (df_is_null(col, r)) 
            continue;

        double v = df__col_val_f64(col, r);
        if (v != v) 
            continue;

        if (!found || v < best) { 
            best = v; 
            found = true; 
        }
    }

    return found ? best : (double)NAN;
}

static double df__col_max_f64(const void *col)
{
    if (!df__col_is_num(col))
        return (double)NAN;

    double best = 0.0;
    bool found = false;
    size_t len = df_len(col);
    const double *plain = df__plain_f64(col);
    for (size_t r = 0; plain && r < len; r++) {
        if (plain[r] == plain[r] && (!found || plain[r] > best)) {
            best = plain[r];
            found = true;
        }
    }
    if (plain)
        return found ? best : (double)NAN;

    for (size_t r = 0; r < len; r++) {
        if (df_is_null(col, r)) 
            continue;

        double v = df__col_val_f64(col, r);
        if (v != v) 
            continue;

        if (!found || v > best) { 
            best = v; 
            found = true; 
        }
    }

    return found ? best : (double)NAN;
}

static bool df__col_is_int(const void *col)
{
    return df__col_is_num(col) && !df__hdr(col)->is_flt && df__hdr(col)->type != DF_T_OTHER;
}

/* The value of one row as int64. False if an unsigned value does not fit. */
static bool df__col_val_i64(const void *col, size_t r, int64_t *out)
{
    const df_col_hdr *h = df__hdr(col);
    const char *p = (const char *)col + r * h->elem_size;

    if (h->is_uns) {
        uint64_t u = df__load_u64(p, h->elem_size);
        if (u > INT64_MAX)
            return false;

        *out = (int64_t)u;
    } else {
        *out = df__load_i64(p, h->elem_size);
    }

    return true;
}

static bool df__add_i64(int64_t *sum, int64_t v)
{
    if (v > 0 ? *sum > INT64_MAX - v : *sum < INT64_MIN - v)
        return false;

    *sum += v;

    return true;
}

typedef enum { DF__INT_OK, DF__INT_EMPTY, DF__INT_OVERFLOW } df__int_result;

/* The smallest or largest value of an unsigned column. It must fit int64_t. */
static df__int_result df__col_uns_extreme(const void *col, bool want_min, int64_t *out)
{
    const df_col_hdr *h = df__hdr(col);
    uint64_t best = 0;
    size_t n = 0;

    for (size_t r = 0; r < df_len(col); r++) {
        if (df_is_null(col, r))
            continue;

        uint64_t u = df__load_u64((const char *)col + r * h->elem_size, h->elem_size);
        if (n == 0 || (want_min ? u < best : u > best))
            best = u;
        n++;
    }

    if (n == 0)
        return DF__INT_EMPTY;
    if (best > INT64_MAX)
        return DF__INT_OVERFLOW;

    *out = (int64_t)best;
    return DF__INT_OK;
}

typedef df__int_result (*df__int_fn)(const void *col, int64_t *out);
typedef double (*df__f64_fn)(const void *col);

/* One step of an exact sum, min or max. acc holds the result so far over n earlier values.
 * False if the step overflows. The group code uses these too. */
typedef bool (*df__step_fn)(int64_t *acc, size_t n, int64_t v);

static bool df__step_sum(int64_t *acc, size_t n, int64_t v)
{
    (void)n;
    return df__add_i64(acc, v);
}

static bool df__step_min(int64_t *acc, size_t n, int64_t v)
{
    if (n == 0 || v < *acc)
        *acc = v;
    return true;
}

static bool df__step_max(int64_t *acc, size_t n, int64_t v)
{
    if (n == 0 || v > *acc)
        *acc = v;
    return true;
}

/* NULL for an operation that is not an exact integer one. */
static df__step_fn df__step_for(df_agg_op op)
{
    switch (op) {
    case DF__AGG_SUM_INT: return df__step_sum;
    case DF__AGG_MIN_INT: return df__step_min;
    case DF__AGG_MAX_INT: return df__step_max;
    default:              return NULL;
    }
}

/* Apply step to every value of an integer column. Sets no message. */
static df__int_result df__int_fold(const void *col, df__step_fn step, bool empty_ok, int64_t *out)
{
    int64_t acc = 0, v = 0;
    size_t n = 0;
    for (size_t r = 0; r < df_len(col); r++) {
        if (df_is_null(col, r))
            continue;
        if (!df__col_val_i64(col, r, &v) || !step(&acc, n, v))
            return DF__INT_OVERFLOW;
        n++;
    }

    if (n == 0 && !empty_ok)
        return DF__INT_EMPTY;

    *out = acc;
    return DF__INT_OK;
}

typedef double (*df__f64_fn)(const void *col);

/* The sum of no values is 0. */
static df__int_result df__int_sum(const void *col, int64_t *out)
{
    const int64_t *plain = df__plain_i64(col);
    if (plain) {
        int64_t acc = 0;
        for (size_t r = 0; r < df_len(col); r++) {
            if (!df__add_i64(&acc, plain[r]))
                return DF__INT_OVERFLOW;
        }
        *out = acc;
        return DF__INT_OK;
    }
    return df__int_fold(col, df__step_sum, true, out);
}

static df__int_result df__int_min(const void *col, int64_t *out)
{
    const int64_t *plain = df__plain_i64(col);
    if (plain && df_len(col) > 0) {
        int64_t best = plain[0];
        for (size_t r = 1; r < df_len(col); r++) {
            if (plain[r] < best)
                best = plain[r];
        }
        *out = best;
        return DF__INT_OK;
    }
    if (df__hdr(col)->is_uns)
        return df__col_uns_extreme(col, true, out);
    return df__int_fold(col, df__step_min, false, out);
}

static df__int_result df__int_max(const void *col, int64_t *out)
{
    const int64_t *plain = df__plain_i64(col);
    if (plain && df_len(col) > 0) {
        int64_t best = plain[0];
        for (size_t r = 1; r < df_len(col); r++) {
            if (plain[r] > best)
                best = plain[r];
        }
        *out = best;
        return DF__INT_OK;
    }
    if (df__hdr(col)->is_uns)
        return df__col_uns_extreme(col, false, out);
    return df__int_fold(col, df__step_max, false, out);
}

/* Exact for an integer column, a double for any other number column. */
static df_val df__col_num(const void *col, df__int_fn exact, df__f64_fn approx)
{
    df_val r = { DF_VAL_NULL, { 0 } };
    if (!df__col_is_num(col))
        return r;

    if (!df__col_is_int(col)) {
        double f = approx(col);
        if (f == f) {
            r.type = DF_VAL_FLOAT;
            r.f = f;
        }
        return r;
    }

    int64_t value = 0;
    df__int_result res = exact(col, &value);
    if (res == DF__INT_OVERFLOW)
        df__set_error("integer overflow: the exact result does not fit in int64_t");
    if (res == DF__INT_OK) {
        r.type = DF_VAL_INT;
        r.i = value;
    }
    return r;
}

DF_API df_val df_col_sum(const void *col)
{
    return df__col_num(col, df__int_sum, df__col_sum_f64);
}

DF_API df_val df_col_min(const void *col)
{
    return df__col_num(col, df__int_min, df__col_min_f64);
}

DF_API df_val df_col_max(const void *col)
{
    return df__col_num(col, df__int_max, df__col_max_f64);
}

typedef struct {
    size_t n;                 /* values that are not null or NaN */
    double mean, std, min, max;
} df__stats;

typedef struct {
    size_t n;
    double sum;
    double welford;
    double m2;
    double lo;
    double hi;
} df__stats_acc;

static inline void df__stats_push(df__stats_acc *acc, double v)
{
    if (v != v)
        return;
    acc->n++;
    acc->sum += v;
    double delta = v - acc->welford;
    acc->welford += delta / (double)acc->n;
    acc->m2 += delta * (v - acc->welford);
    if (acc->n == 1 || v < acc->lo)
        acc->lo = v;
    if (acc->n == 1 || v > acc->hi)
        acc->hi = v;
}

typedef struct {
    size_t n;
    double sum, lo, hi;
} df__lane;

static inline void df__lane_push(df__lane *l, double e)
{
    bool ok = e == e;                 /* a NaN is skipped */
    l->n += ok;
    l->sum += ok ? e : 0.0;
    l->lo = e < l->lo ? e : l->lo;
    l->hi = e > l->hi ? e : l->hi;
}

static inline void df__lane_init(df__lane *l)
{
    l->n = 0;
    l->sum = 0.0;
    l->lo = (double)INFINITY;
    l->hi = -(double)INFINITY;
}

/* The count, the mean, the least and the greatest from four lanes. */
static df__stats df__lanes_join(const df__lane *l)
{
    size_t n = l[0].n + l[1].n + l[2].n + l[3].n;
    df__stats st = { n, (double)NAN, (double)NAN, (double)NAN, (double)NAN };
    if (n == 0)
        return st;

    st.mean = ((l[0].sum + l[1].sum) + (l[2].sum + l[3].sum)) / (double)n;
    st.min = l[0].lo;
    st.max = l[0].hi;
    for (int k = 1; k < 4; k++) {
        st.min = l[k].lo < st.min ? l[k].lo : st.min;
        st.max = l[k].hi > st.max ? l[k].hi : st.max;
    }
    return st;
}

static inline void df__square_push(double *m, double e, double mean)
{
    double d = e - mean;
    *m += e == e ? d * d : 0.0;
}

/* The statistics of an array with no nulls, in two passes. The first pass takes the count,
 * the sum, the least and the greatest; the second takes the squares around the mean. Each
 * pass keeps four separate running values and does not divide in its loop, so the CPU
 * does not wait on one result before it starts the next. */
#define DF__AT(r) (valid && !valid[r] ? (double)NAN : (double)v[r])
#define DF__STATS_FN(NAME, T) \
static df__stats NAME(const T *v, const uint8_t *valid, size_t len) \
{ \
    df__lane l[4]; \
    for (int k = 0; k < 4; k++) \
        df__lane_init(&l[k]); \
    size_t r = 0; \
    for (; r + 4 <= len; r += 4) { \
        df__lane_push(&l[0], DF__AT(r)); \
        df__lane_push(&l[1], DF__AT(r + 1)); \
        df__lane_push(&l[2], DF__AT(r + 2)); \
        df__lane_push(&l[3], DF__AT(r + 3)); \
    } \
    for (; r < len; r++) \
        df__lane_push(&l[0], DF__AT(r)); \
    df__stats st = df__lanes_join(l); \
    if (st.n < 2) \
        return st; \
    double m0 = 0, m1 = 0, m2 = 0, m3 = 0; \
    for (r = 0; r + 4 <= len; r += 4) { \
        df__square_push(&m0, DF__AT(r), st.mean); \
        df__square_push(&m1, DF__AT(r + 1), st.mean); \
        df__square_push(&m2, DF__AT(r + 2), st.mean); \
        df__square_push(&m3, DF__AT(r + 3), st.mean); \
    } \
    for (; r < len; r++) \
        df__square_push(&m0, DF__AT(r), st.mean); \
    st.std = df__sqrt(((m0 + m1) + (m2 + m3)) / (double)(st.n - 1)); \
    return st; \
}

DF__STATS_FN(df__stats_f64, double)
DF__STATS_FN(df__stats_i64, int64_t)
#undef DF__STATS_FN
#undef DF__AT

/* The mean, std, least and greatest of a number column. */
static df__stats df__col_stats(const void *col)
{
    const df_col_hdr *h = df__hdr(col);
    size_t len = h->len;
    df__stats_acc acc = { 0, 0.0, 0.0, 0.0, 0.0, 0.0 };
    bool plain_f64 = h->is_flt && h->elem_size == 8;
    bool plain_i64 = !h->is_flt && !h->is_uns && h->elem_size == 8;

    if (plain_f64)
        return df__stats_f64((const double *)col, h->valid, len);
    if (plain_i64)
        return df__stats_i64((const int64_t *)col, h->valid, len);

    if (plain_f64) {
        const double *vals = (const double *)col;
        for (size_t r = 0; r < len; r++) {
            if (!h->valid || h->valid[r])
                df__stats_push(&acc, vals[r]);
        }
    } else if (plain_i64) {
        const int64_t *vals = (const int64_t *)col;
        for (size_t r = 0; r < len; r++) {
            if (!h->valid || h->valid[r])
                df__stats_push(&acc, (double)vals[r]);
        }
    } else {
        for (size_t r = 0; r < len; r++) {
            if (!h->valid || h->valid[r])
                df__stats_push(&acc, df__col_val_f64(col, r));
        }
    }

    df__stats s = { acc.n, (double)NAN, (double)NAN, (double)NAN, (double)NAN };
    if (acc.n) {
        s.mean = acc.sum / (double)acc.n;
        s.min = acc.lo;
        s.max = acc.hi;
    }
    if (acc.n > 1)
        s.std = df__sqrt(acc.m2 / (double)(acc.n - 1));
    return s;
}

/* One min or max cell of df_describe, when the table has date columns. */
static bool df__describe_time(char ***out, int kind, int64_t secs)
{
    char buf[64];
    df__format_time(buf, sizeof(buf), secs, kind);
    return df_push(*out, buf);
}

static bool df__describe_text(char ***out, double v)
{
    char buf[400];
    /* The same rule as df_print uses for floats. */
    double mag = v < 0 ? -v : v;
    const char *fmt = mag >= 1e15 ? "%.6g" : (mag > 0 && mag < 0.01) ? "%.3g" : "%.2f";
    snprintf(buf, sizeof(buf), fmt, v);

    return df_push(*out, buf);
}

static int df__cmp_f64(const void *a, const void *b)
{
    double x = *(const double *)a, y = *(const double *)b;
    return (x > y) - (x < y);
}

typedef struct {
    size_t eq_lo;
    size_t eq_hi;
} df__eq_range;

static inline void df__swap_f64(double *a, double *b)
{
    double tmp = *a;
    *a = *b;
    *b = tmp;
}

static double df__median3(double a, double b, double c)
{
    if (a > b) {
        df__swap_f64(&a, &b);
    }
    if (b > c) {
        b = c;
        if (a > b) {
            b = a;
        }
    }
    return b;
}

/* Partition v[lo..hi) around pivot into three half-open ranges:
 *   [lo,    eq_lo) : values <  pivot
 *   [eq_lo, eq_hi) : values == pivot
 *   [eq_hi, hi)    : values >  pivot
 */
static df__eq_range df__partition_3way(double *v, size_t lo, size_t hi, double pivot)
{
    size_t eq_lo = lo;
    size_t eq_hi = hi;
    size_t i = lo;

    while (i < eq_hi) {
        if (v[i] < pivot) {
            df__swap_f64(&v[i], &v[eq_lo]);
            eq_lo++;
            i++;
        } else if (v[i] > pivot) {
            eq_hi--;
            df__swap_f64(&v[i], &v[eq_hi]);
        } else {
            i++;
        }
    }

    return (df__eq_range){ .eq_lo = eq_lo, .eq_hi = eq_hi };
}

/* Reorder v[0..n) so v[k] holds its sorted value, with all values in v[0..k) <= v[k].
 * Precondition: v != NULL, n > 0, k < n, and v contains no NaN.
 * Falls back to qsort for small partitions or after too many poor pivots.
 */
static void df__select_k(double *v, size_t n, size_t k)
{
    if (v == NULL || n == 0 || k >= n) {
        DF_ASSERT(v != NULL && n > 0 && k < n);
        return;
    }
    if (n == 1) {
        return;
    }

    size_t lo = 0;
    size_t hi = n;
    int rounds_left = DF__SELECT_MAX_ROUNDS;

    while (hi - lo > DF__SELECT_SMALL_RANGE && rounds_left > 0) {
        rounds_left--;

        size_t mid = lo + (hi - lo) / 2;
        double pivot = df__median3(v[lo], v[mid], v[hi - 1]);
        df__eq_range eq = df__partition_3way(v, lo, hi, pivot);

        if (k >= eq.eq_lo && k < eq.eq_hi) {
            return;
        }
        if (k < eq.eq_lo) {
            hi = eq.eq_lo;
        } else {
            lo = eq.eq_hi;
        }
    }

    if (hi - lo > 1) {
        qsort(v + lo, hi - lo, sizeof(*v), df__cmp_f64);
    }
}

/* The quantile of v, which is reordered. n is at least 1. */
static double df__quantile_select(double *v, size_t n, double q)
{
    double pos = q * (double)(n - 1);
    size_t k = (size_t)pos;
    double frac = pos - (double)k;

    df__select_k(v, n, k);
    if (!(frac > 0) || k + 1 >= n)
        return v[k];

    double next = v[k + 1];                 /* the smallest value after v[k] */
    for (size_t i = k + 2; i < n; i++) {
        if (v[i] < next)
            next = v[i];
    }
    if (v[k] == next)
        return v[k];
    return (1.0 - frac) * v[k] + frac * next;
}

static double df__col_quantile_f64(const void *col, double q)
{
    if (!df__col_is_num(col) || !(q >= 0.0 && q <= 1.0)) {
        df__set_error("a quantile needs a numeric column and q from 0 to 1");
        return (double)NAN;
    }

    size_t len = df_len(col), n = 0;
    if (len == 0)
        return (double)NAN;

    double *v = (double *)DF_MALLOC(len * sizeof(double));
    if (!v) {
        df__set_error("out of memory");
        return (double)NAN;
    }

    for (size_t r = 0; r < len; r++) {
        if (df_is_null(col, r))
            continue;
        double x = df__col_val_f64(col, r);
        if (x == x)
            v[n++] = x;
    }

    double result = n ? df__quantile_select(v, n, q) : (double)NAN;
    DF_FREE(v);

    return result;
}

/* A double result: NaN means there is no value. */
static df_val df__val_f64(double v)
{
    df_val r = { DF_VAL_NULL, { 0 } };
    if (v == v) {
        r.type = DF_VAL_FLOAT;
        r.f = v;
    }
    return r;
}

DF_API df_val df_col_mean(const void *col)
{
    return df__val_f64(df__col_mean_f64(col));
}

DF_API df_val df_col_std(const void *col)
{
    /* The same numbers as df_describe shows. */
    return df__col_is_num(col) ? df__val_f64(df__col_stats(col).std) : df__val_f64((double)NAN);
}

DF_API df_val df_col_quantile(const void *col, double q)
{
    return df__val_f64(df__col_quantile_f64(col, q));
}

DF_API df_val df_col_median(const void *col)
{
    return df__val_f64(df__col_quantile_f64(col, 0.5));
}

static bool df__describe_push_minmax(const void *col, bool has, bool is_date, bool dates,
                                     const df__stats *st, double **lo, double **hi,
                                     char ***lo_text, char ***hi_text)
{
    if (!dates) {
        return has ? df_push(*lo, st->min) && df_push(*hi, st->max)
                   : df_push_null(*lo) && df_push_null(*hi);
    }
    if (!has)
        return df_push_null(*lo_text) && df_push_null(*hi_text);
    if (is_date) {
        int64_t dlo = 0, dhi = 0;
        df_val vmin = df_col_min(col), vmax = df_col_max(col);
        dlo = df_val_i64(vmin);
        dhi = df_val_i64(vmax);
        return !df_val_is_null(vmin) && !df_val_is_null(vmax)
            && df__describe_time(lo_text, df__hdr(col)->time_kind, dlo)
            && df__describe_time(hi_text, df__hdr(col)->time_kind, dhi);
    }
    return df__describe_text(lo_text, st->min) && df__describe_text(hi_text, st->max);
}

DF_API void df_describe(const df_t *df)
{
    if (!df || df->ncols == 0) {
        puts("[empty dataframe]");
        return;
    }

    const char **names = NULL;
    int64_t *count = NULL, *nulls = NULL;
    double  *mean = NULL, *std = NULL, *lo = NULL, *hi = NULL;
    char   **lo_text = NULL, **hi_text = NULL;
    bool ok = true, dates = false;

    for (size_t c = 0; c < df->ncols; c++)
        dates = dates || df__hdr(df->cols[c])->time_kind;

    for (size_t c = 0; ok && c < df->ncols; c++) {
        const void *col = df->cols[c];
        size_t nc = df_null_count(col);
        size_t vc = df_len(col) - nc;
        const char *cname = df_col_name(col);
        bool has = df__col_is_num(col) && vc > 0;
        bool is_date = df__hdr(col)->time_kind != 0;

        ok = df_push(names, cname ? cname : "")
          && df_push(count, (int64_t)vc)
          && df_push(nulls, (int64_t)nc);

        df__stats st = { 0, (double)NAN, (double)NAN, (double)NAN, (double)NAN };
        if (has && !is_date)
            st = df__col_stats(col);

        /* A date has a first and a last value, but no mean or std. */
        if (ok && has && !is_date) {
            double sd = st.std;
            ok = df_push(mean, st.mean)
              && (sd == sd ? df_push(std, sd) : df_push_null(std));
        } else if (ok) {
            ok = df_push_null(mean) && df_push_null(std);
        }

        if (ok) {
            ok = df__describe_push_minmax(col, has, is_date, dates, &st,
                                          &lo, &hi, &lo_text, &hi_text);
        }
    }

    df_t *summary = ok ? df_new() : NULL;
    if (summary && df_add(summary, "column", names) && df_add(summary, "count", count)
                && df_add(summary, "nulls",  nulls) && df_add(summary, "mean",  mean)
                && df_add(summary, "std",    std)
                && (dates ? df_add(summary, "min", lo_text) && df_add(summary, "max", hi_text)
                          : df_add(summary, "min", lo) && df_add(summary, "max", hi))) {
        df_print(summary, 0);
        df_free(summary);
        return;
    }

    /* Free the columns that the summary does not own. */
    void *cols[] = { names, count, nulls, mean, std, lo, hi, lo_text, hi_text };
    for (size_t i = 0; i < sizeof(cols) / sizeof(*cols); i++) {
        if (cols[i] && !df__hdr(cols[i])->in_frame)
            df__col_free(cols[i]);
    }
    df_free(summary);
}


/* ==================== Shared Hash & Gather Helpers ==================== */

static size_t df__agg_find_col(const df_t *df, const char *name)
{
    if (!df || !name) return SIZE_MAX;
    for (size_t c = 0; c < df->ncols; c++) {
        const char *cname = df_col_name(df->cols[c]);
        if (cname && strcmp(cname, name) == 0)
            return c;
    }
    return SIZE_MAX;
}

static uint64_t df__fnv1a(const void *data, size_t n)
{
    const uint8_t *p = (const uint8_t *)data;
    uint64_t h = 14695981039346656037ULL;
    for (size_t i = 0; i < n; i++) {
        h ^= p[i];
        h *= 1099511628211ULL;
    }
    return h;
}

static bool df__key_is_int(const df_col_hdr *h)
{
    return !h->own_ptrs && !h->is_flt && h->type != DF_T_OTHER && df__is_int_size(h->elem_size);
}

/* Keys are hashed in batches, as a database does: the type of a column is
 * decided once for each batch, and then one tight loop runs. */
#define DF__NULL_HASH 0x9E3779B97F4A7C15ULL

/* Spread the bits of a 64-bit value (the splitmix64 finaliser). */
static inline uint64_t df__mix(uint64_t x)
{
    x ^= x >> 30;
    x *= 0xBF58476D1CE4E5B9ULL;
    x ^= x >> 27;
    x *= 0x94D049BB133111EBULL;
    return x ^ (x >> 31);
}

static inline uint64_t df__float_hash(double v)
{
    if (v == 0.0) v = 0.0;          /* -0.0 equals 0.0 */
    if (v != v) v = (double)NAN;    /* every NaN is the same key */
    uint64_t bits;
    memcpy(&bits, &v, sizeof(bits));
    return df__mix(bits);
}

static void df__hash_ints(const df_col_hdr *h, const char *base, size_t n, uint64_t *out)
{
    if (h->elem_size == 1 && h->is_uns) {
        const uint8_t *v = (const uint8_t *)base;
        for (size_t i = 0; i < n; i++) out[i] = df__mix(v[i]);
    } else if (h->elem_size == 1) {
        const int8_t *v = (const int8_t *)base;
        for (size_t i = 0; i < n; i++) out[i] = df__mix((uint64_t)(int64_t)v[i]);
    } else if (h->elem_size == 2 && h->is_uns) {
        const uint16_t *v = (const uint16_t *)(const void *)base;
        for (size_t i = 0; i < n; i++) out[i] = df__mix(v[i]);
    } else if (h->elem_size == 2) {
        const int16_t *v = (const int16_t *)(const void *)base;
        for (size_t i = 0; i < n; i++) out[i] = df__mix((uint64_t)(int64_t)v[i]);
    } else if (h->elem_size == 4 && h->is_uns) {
        const uint32_t *v = (const uint32_t *)(const void *)base;
        for (size_t i = 0; i < n; i++) out[i] = df__mix(v[i]);
    } else if (h->elem_size == 4) {
        const int32_t *v = (const int32_t *)(const void *)base;
        for (size_t i = 0; i < n; i++) out[i] = df__mix((uint64_t)(int64_t)v[i]);
    } else {
        const uint64_t *v = (const uint64_t *)(const void *)base;
        for (size_t i = 0; i < n; i++) out[i] = df__mix(v[i]);
    }
}

/* The hashes of rows from..from+n-1 of one column. Integers of every width and
 * signedness hash by value, so int and int64_t keys can match. */
static void df__hash_batch(const void *col, size_t from, size_t n, uint64_t *out)
{
    const df_col_hdr *h = df__hdr(col);
    const char *base = (const char *)col + from * h->elem_size;

    if (h->own_ptrs) {
        const char *const *s = (const char *const *)(const void *)base;
        for (size_t i = 0; i < n; i++) {
            bool valid = (!h->valid || h->valid[from + i]) && s[i];
            out[i] = valid ? df__fnv1a(s[i], strlen(s[i])) : DF__NULL_HASH;
        }
    } else if (h->is_flt && h->elem_size == 8) {
        const double *v = (const double *)(const void *)base;
        for (size_t i = 0; i < n; i++)
            out[i] = df__float_hash(v[i]);
    } else if (h->is_flt) {
        const float *v = (const float *)(const void *)base;
        for (size_t i = 0; i < n; i++)
            out[i] = df__float_hash((double)v[i]);
    } else if (df__key_is_int(h)) {
        df__hash_ints(h, base, n, out);
    } else {
        for (size_t i = 0; i < n; i++)
            out[i] = df__fnv1a(base + i * h->elem_size, h->elem_size);
    }

    if (!h->valid)
        return;

    for (size_t i = 0; i < n; i++) {
        if (!h->valid[from + i])
            out[i] = DF__NULL_HASH;
    }
}

static bool df__key_eq(const void *ca, size_t ra, const void *cb, size_t rb)
{
    bool na = df_is_null(ca, ra), nb = df_is_null(cb, rb);
    if (na || nb) return na == nb;

    const df_col_hdr *ha = df__hdr(ca), *hb = df__hdr(cb);
    const char *pa = (const char *)ca + ra * ha->elem_size;
    const char *pb = (const char *)cb + rb * hb->elem_size;

    if (ha->own_ptrs && hb->own_ptrs) {
        const char *sa = *(const char *const *)pa;
        const char *sb = *(const char *const *)pb;
        return strcmp(sa ? sa : "", sb ? sb : "") == 0;
    }
    if (ha->is_flt && hb->is_flt) {
        double va = df__load_f64(pa, ha->elem_size);
        double vb = df__load_f64(pb, hb->elem_size);
        return va == vb || (va != va && vb != vb);
    }
    if (df__key_is_int(ha) && df__key_is_int(hb)) {
        bool neg_a = !ha->is_uns && df__load_i64(pa, ha->elem_size) < 0;
        bool neg_b = !hb->is_uns && df__load_i64(pb, hb->elem_size) < 0;
        uint64_t va = ha->is_uns ? df__load_u64(pa, ha->elem_size)
                                 : (uint64_t)df__load_i64(pa, ha->elem_size);
        uint64_t vb = hb->is_uns ? df__load_u64(pb, hb->elem_size)
                                 : (uint64_t)df__load_i64(pb, hb->elem_size);
        return neg_a == neg_b && va == vb;
    }
    if (ha->elem_size != hb->elem_size)
        return false;
    return memcmp(pa, pb, ha->elem_size) == 0;
}

/* Smallest power of two >= n (at least DF__HASH_MIN_CAP), or 0 on overflow. */
static size_t df__next_pow2(size_t n)
{
    if (n > (SIZE_MAX >> 1) + 1)
        return 0;

    size_t cap = DF__HASH_MIN_CAP;
    while (cap < n)
        cap *= 2;
    return cap;
}

static void df__gather_fixed(void *dst, const void *src, size_t esz,
                             const size_t *indices, size_t count)
{
    if (esz == 8) {
        const uint64_t *in = (const uint64_t *)src;
        uint64_t *out = (uint64_t *)dst;
        for (size_t i = 0; i < count; i++)
            out[i] = indices[i] == SIZE_MAX ? 0 : in[indices[i]];
        return;
    }
    if (esz == 4) {
        const uint32_t *in = (const uint32_t *)src;
        uint32_t *out = (uint32_t *)dst;
        for (size_t i = 0; i < count; i++)
            out[i] = indices[i] == SIZE_MAX ? 0 : in[indices[i]];
        return;
    }
    if (esz == 2) {
        const uint16_t *in = (const uint16_t *)src;
        uint16_t *out = (uint16_t *)dst;
        for (size_t i = 0; i < count; i++)
            out[i] = indices[i] == SIZE_MAX ? 0 : in[indices[i]];
        return;
    }
    if (esz == 1) {
        const uint8_t *in = (const uint8_t *)src;
        uint8_t *out = (uint8_t *)dst;
        for (size_t i = 0; i < count; i++)
            out[i] = indices[i] == SIZE_MAX ? 0 : in[indices[i]];
        return;
    }
    for (size_t i = 0; i < count; i++) {
        char *out = (char *)dst + i * esz;
        if (indices[i] == SIZE_MAX)
            memset(out, 0, esz);
        else
            memcpy(out, (const char *)src + indices[i] * esz, esz);
    }
}

/* A new column with the rows of src listed in indices; SIZE_MAX gives a null. */
static void *df__gather_col(const void *src, const size_t *indices, size_t count, const char *name)
{
    const df_col_hdr *sh = df__hdr(src);
    size_t esz = sh->elem_size;
    void *dst = df__col_grow(NULL, count, esz);
    if (!dst) return NULL;

    df_col_hdr *dh = df__hdr(dst);
    *dh = (df_col_hdr){
        .cap = dh->cap, .elem_size = esz,
        .type = sh->type, .own_ptrs = sh->own_ptrs,
        .is_flt = sh->is_flt, .is_uns = sh->is_uns, .time_kind = sh->time_kind,
    };

    /* Does any row become null? Only then are null flags needed. */
    bool nulls = sh->null_count > 0;
    for (size_t i = 0; !nulls && i < count; i++)
        nulls = indices[i] == SIZE_MAX;

    if (nulls) {
        dh->valid = (uint8_t *)DF_MALLOC(dh->cap);
        if (!dh->valid) { df__col_free(dst); return NULL; }
        memset(dh->valid, 1, dh->cap);
        dh->valid_cap = dh->cap;
    }

    if (sh->own_ptrs) {
        char *const *in = (char *const *)src;
        char **out = (char **)dst;
        for (size_t i = 0; i < count; i++) {
            size_t r = indices[i];
            bool null = r == SIZE_MAX || (sh->valid && !sh->valid[r]);
            out[i] = null ? NULL : df__str_retain(in[r]);
        }
    } else {
        df__gather_fixed(dst, src, esz, indices, count);
    }

    if (nulls) {
        for (size_t i = 0; i < count; i++) {
            size_t r = indices[i];
            if (r == SIZE_MAX || (sh->valid && !sh->valid[r])) {
                dh->valid[i] = 0;
                dh->null_count++;
                memset((char *)dst + i * esz, 0, esz);   /* a null reads as zero */
            }
        }
    }
    dh->len = count;

    const char *cname = name ? name : sh->name;
    if (cname) {
        dh->name = df__strdup(cname);
        if (!dh->name) { df__col_free(dst); return NULL; }
    }
    return dst;
}

/* ---------- keys of one or more columns ---------- */

static void df__keys_hash_batch(void *const *keys, size_t nkeys, size_t from, size_t n,
                                uint64_t *out)
{
    uint64_t more[DF__BATCH];

    df__hash_batch(keys[0], from, n, out);
    for (size_t k = 1; k < nkeys; k++) {
        df__hash_batch(keys[k], from, n, more);
        for (size_t i = 0; i < n; i++)
            out[i] = (out[i] * 1099511628211ULL) ^ more[i];
    }
}

/* A key that is one 64-bit integer column without nulls can be compared in
 * place, without looking at the column type again. */
static const uint64_t *df__plain_key(void *const *keys, size_t nkeys)
{
    if (nkeys != 1)
        return NULL;

    const df_col_hdr *h = df__hdr(keys[0]);
    bool plain = df__key_is_int(h) && h->elem_size == 8 && h->null_count == 0;
    return plain ? (const uint64_t *)keys[0] : NULL;
}

static bool df__keys_eq(void *const *a, size_t ra, void *const *b, size_t rb, size_t nkeys)
{
    for (size_t k = 0; k < nkeys; k++) {
        if (!df__key_eq(a[k], ra, b[k], rb))
            return false;
    }
    return true;
}

static size_t df__count_names(const char *const *names)
{
    size_t n = 0;
    while (names && names[n])
        n++;
    return n;
}

typedef struct {
    size_t  count;
    double  sum;
    double  min_v;
    double  max_v;
    int64_t exact;     /* the *_INT operations */
} df__acc;

/* A slot holds a group number and the hash of its key. The table starts small
 * and grows with the number of groups, not with the number of rows. */
typedef struct {
    uint64_t hash;
    size_t   gid;      /* SIZE_MAX: the slot is empty */
} df__slot;

static df__slot *df__slots_new(size_t cap)
{
    if (cap == 0 || cap > SIZE_MAX / sizeof(df__slot))
        return NULL;

    df__slot *s = (df__slot *)DF_MALLOC(cap * sizeof(df__slot));
    if (s) {
        for (size_t i = 0; i < cap; i++)
            s[i].gid = SIZE_MAX;
    }
    return s;
}

static bool df__slots_grow(df__slot **slots, size_t *cap)
{
    if (*cap > SIZE_MAX / 2)
        return false;

    size_t bigger = *cap * 2;
    df__slot *next = df__slots_new(bigger);
    if (!next)
        return false;

    for (size_t i = 0; i < *cap; i++) {
        if ((*slots)[i].gid == SIZE_MAX)
            continue;
        size_t pos = (size_t)(*slots)[i].hash & (bigger - 1);
        while (next[pos].gid != SIZE_MAX)
            pos = (pos + 1) & (bigger - 1);
        next[pos] = (*slots)[i];
    }

    DF_FREE(*slots);
    *slots = next;
    *cap = bigger;
    return true;
}

typedef struct {
    df__slot *slots;
    size_t    cap;
    size_t    ngroups;
} df__group_ht;

static bool df__group_insert(df__group_ht *ht, void *const *keys, size_t nkeys,
                             const uint64_t *plain, size_t row, uint64_t hash,
                             size_t *row_gid, size_t *rep_row)
{
    size_t pos = (size_t)hash & (ht->cap - 1);
    for (;;) {
        size_t gid = ht->slots[pos].gid;
        if (gid == SIZE_MAX) {
            gid = ht->ngroups++;
            ht->slots[pos].gid = gid;
            ht->slots[pos].hash = hash;
            rep_row[gid] = row;
            row_gid[row] = gid;
            if (ht->ngroups > ht->cap / 2)
                return df__slots_grow(&ht->slots, &ht->cap);
            return true;
        }
        bool match = ht->slots[pos].hash == hash
                  && (plain ? plain[rep_row[gid]] == plain[row]
                            : df__keys_eq(keys, rep_row[gid], keys, row, nkeys));
        if (match) {
            row_gid[row] = gid;
            return true;
        }
        pos = (pos + 1) & (ht->cap - 1);
    }
}

/* Give every row its group number. Groups are numbered in order of first
 * appearance, and rep_row[g] is the first row of group g. */
static bool df__group_rows(void *const *keys, size_t nkeys, size_t nrows,
                           size_t *row_gid, size_t *rep_row, size_t *out_ngroups)
{
    df__group_ht ht = { df__slots_new(DF__GROUP_INIT_CAP), DF__GROUP_INIT_CAP, 0 };
    if (!ht.slots)
        return false;

    const uint64_t *plain = df__plain_key(keys, nkeys);
    uint64_t hashes[DF__BATCH];

    for (size_t from = 0; from < nrows; from += DF__BATCH) {
        size_t n = nrows - from < DF__BATCH ? nrows - from : DF__BATCH;
        df__keys_hash_batch(keys, nkeys, from, n, hashes);

        for (size_t i = 0; i < n; i++) {
            if (!df__group_insert(&ht, keys, nkeys, plain, from + i, hashes[i],
                                  row_gid, rep_row)) {
                DF_FREE(ht.slots);
                return false;
            }
        }
    }

    DF_FREE(ht.slots);
    *out_ngroups = ht.ngroups;
    return true;
}

static bool df__agg_is_int(df_agg_op op)
{
    return op == DF__AGG_SUM_INT || op == DF__AGG_MIN_INT || op == DF__AGG_MAX_INT;
}

static inline void df__acc_add(df__acc *a, double v)
{
    if (v != v)
        return;
    if (a->count == 0 || v < a->min_v)
        a->min_v = v;
    if (a->count == 0 || v > a->max_v)
        a->max_v = v;

    a->sum += v;
    a->count++;
}

/* The common cases, with the type and the operation decided before the loop. */
static bool df__acc_fast(df__acc *accs, df_agg_op op, const void *src,
                         const size_t *row_gid, size_t nrows)
{
    if (op == DF_AGG_COUNT && (!src || df__hdr(src)->null_count == 0)) {
        for (size_t r = 0; r < nrows; r++)
            accs[row_gid[r]].count++;
        return true;
    }

    if (op != DF_AGG_SUM && op != DF_AGG_MEAN && op != DF_AGG_MIN && op != DF_AGG_MAX)
        return false;

    const df_col_hdr *h = df__hdr(src);
    if (h->null_count != 0 || h->elem_size != 8)
        return false;

    if (h->is_flt) {
        const double *v = (const double *)src;
        for (size_t r = 0; r < nrows; r++)
            df__acc_add(&accs[row_gid[r]], v[r]);
        return true;
    }
    if (!h->is_uns) {
        const int64_t *v = (const int64_t *)src;
        for (size_t r = 0; r < nrows; r++)
            df__acc_add(&accs[row_gid[r]], (double)v[r]);
        return true;
    }
    return false;
}

static bool df__acc_column(df__acc *accs, const df_agg *agg, const void *src,
                           const size_t *row_gid, size_t nrows)
{
    if (df__acc_fast(accs, agg->op, src, row_gid, nrows))
        return true;

    df__step_fn step = df__step_for(agg->op);

    for (size_t r = 0; r < nrows; r++) {
        df__acc *a = &accs[row_gid[r]];
        if (agg->op == DF_AGG_COUNT) {
            if (!src || !df_is_null(src, r)) 
                a->count++;

            continue;
        }

        if (df_is_null(src, r)) 
            continue;

        if (step) {
            int64_t v = 0;
            if (!df__col_val_i64(src, r, &v) || !step(&a->exact, a->count, v)) {
                df__set_error("integer overflow in '%s'", agg->alias);
                return false;
            }
            a->count++;
            continue;
        }

        double v = df__col_val_f64(src, r);
        df__acc_add(a, v);
    }

    return true;
}

/* Collect the values of each group side by side, sort each group, and keep
 * the median in acc.sum. */
static bool df__acc_median(df__acc *accs, size_t ngroups, const void *src,
                           const size_t *row_gid, size_t nrows)
{
    double *v = (double *)DF_MALLOC(nrows * sizeof(double));
    size_t *end = (size_t *)DF_CALLOC(ngroups, sizeof(size_t));
    if (!v || !end) {
        df__set_error("out of memory");
        DF_FREE(v);
        DF_FREE(end);
        return false;
    }

    for (size_t r = 0; r < nrows; r++) {
        if (!df_is_null(src, r) && df__col_val_f64(src, r) == df__col_val_f64(src, r))
            accs[row_gid[r]].count++;
    }

    size_t at = 0;
    for (size_t g = 0; g < ngroups; g++) {
        end[g] = at;             /* the start of the group, and then its end */
        at += accs[g].count;
    }

    for (size_t r = 0; r < nrows; r++) {
        if (df_is_null(src, r))
            continue;
        double x = df__col_val_f64(src, r);
        if (x == x)
            v[end[row_gid[r]]++] = x;
    }

    for (size_t g = 0; g < ngroups; g++) {
        size_t n = accs[g].count;
        if (n == 0)
            continue;
        accs[g].sum = df__quantile_select(v + end[g] - n, n, 0.5);
    }

    DF_FREE(v);
    DF_FREE(end);
    return true;
}

/* Group by the keys and the value together: each such group is one distinct
 * value inside one group. */
static bool df__acc_nunique(df__acc *accs, void *const *keys, size_t nkeys, const void *src,
                            const size_t *row_gid, size_t nrows)
{
    void **both = (void **)DF_MALLOC((nkeys + 1) * sizeof(void *));
    size_t *pair = (size_t *)DF_MALLOC(nrows * sizeof(size_t));
    size_t *rep = (size_t *)DF_MALLOC(nrows * sizeof(size_t));
    size_t npairs = 0;
    bool ok = both && pair && rep;

    if (ok) {
        memcpy(both, keys, nkeys * sizeof(void *));
        both[nkeys] = (void *)src;
        ok = df__group_rows(both, nkeys + 1, nrows, pair, rep, &npairs);
    }
    for (size_t p = 0; ok && p < npairs; p++) {
        size_t r = rep[p];
        if (!df_is_null(src, r))
            accs[row_gid[r]].count++;
    }
    if (!ok)
        df__set_error("out of memory");

    DF_FREE(both);
    DF_FREE(pair);
    DF_FREE(rep);
    return ok;
}

static void *df__agg_build_col(const df_agg *agg, const df__acc *accs, size_t ngroups,
                               const void *src)
{
    bool counts = agg->op == DF_AGG_COUNT || agg->op == DF_AGG_NUNIQUE;
    bool is_i64 = counts || df__agg_is_int(agg->op);
    /* The smallest or largest date is a date, in the type of the column. */
    bool timed = (agg->op == DF__AGG_MIN_INT || agg->op == DF__AGG_MAX_INT)
              && src && df__hdr(src)->time_kind;
    size_t esz = timed ? df__hdr(src)->elem_size : is_i64 ? sizeof(int64_t) : sizeof(double);

    void *col = df__col_grow(NULL, ngroups, esz);
    if (!col)
        return NULL;

    df_col_hdr *h = df__hdr(col);
    h->type = timed ? df__hdr(src)->type : is_i64 ? df__type((int64_t)0) : df__type((double)0);
    h->is_flt = !is_i64;
    h->time_kind = timed ? df__hdr(src)->time_kind : 0;

    for (size_t g = 0; g < ngroups; g++) {
        bool empty = accs[g].count == 0 && !counts
                  && agg->op != DF_AGG_SUM && agg->op != DF__AGG_SUM_INT;
        if (empty) {
            void *next = df__col_push_null(col, esz);
            if (!next) {
                df__col_free(col);
                return NULL;
            }
            col = next;
            continue;
        }

        /* The column has room for every group, so it does not move here. */
        size_t at = df__hdr(col)->len++;
        if (counts)
            ((int64_t *)col)[at] = (int64_t)accs[g].count;
        else if (is_i64)
            df__store_i64((char *)col + at * esz, esz, accs[g].exact);
        else
            ((double *)col)[at] = agg->op == DF_AGG_SUM || agg->op == DF_AGG_MEDIAN ? accs[g].sum
                                : agg->op == DF_AGG_MEAN ? accs[g].sum / (double)accs[g].count
                                : agg->op == DF_AGG_MIN  ? accs[g].min_v
                                                         : accs[g].max_v;
    }

    df__hdr(col)->name = df__strdup(agg->alias);
    if (!df__hdr(col)->name) {
        df__col_free(col);
        return NULL;
    }

    return col;
}

static bool df__group_validate(const df_t *df, const char *const *keys, size_t nkeys,
                               const df_agg *aggs, size_t naggs)
{
    if (!df || nkeys == 0 || !aggs || naggs == 0) {
        df__set_error("group by: needs a dataframe, a key and an aggregation");
        return false;
    }

    for (size_t k = 0; k < nkeys; k++) {
        if (df__agg_find_col(df, keys[k]) == SIZE_MAX) {
            df__set_error("group by: no column '%s'", keys[k]);
            return false;
        }
    }

    for (size_t a = 0; a < naggs; a++) {
        if (!aggs[a].alias) {
            df__set_error("group by: an aggregation has no name");
            return false;
        }
        if (aggs[a].op == DF_AGG_COUNT && !aggs[a].col)
            continue;
        if ((unsigned)aggs[a].op > DF_AGG_NUNIQUE) {
            df__set_error("group by: unknown aggregation");
            return false;
        }

        size_t ci = df__agg_find_col(df, aggs[a].col);
        if (ci == SIZE_MAX) {
            df__set_error("group by: no column '%s'", aggs[a].col ? aggs[a].col : "(null)");
            return false;
        }
        if ((int)aggs[a].op < 0 || aggs[a].op > DF_AGG_NUNIQUE) {
            df__set_error("group by: unknown aggregation for '%s'", aggs[a].alias);
            return false;
        }
        if (aggs[a].op != DF_AGG_COUNT && aggs[a].op != DF_AGG_NUNIQUE
            && !df__col_is_num(df->cols[ci])) {
            df__set_error("group by: column '%s' is not numeric", aggs[a].col);
            return false;
        }
        bool adds = aggs[a].op == DF_AGG_SUM || aggs[a].op == DF__AGG_SUM_INT
                 || aggs[a].op == DF_AGG_MEAN || aggs[a].op == DF_AGG_MEDIAN;
        if (adds && df__hdr(df->cols[ci])->time_kind) {
            df__set_error("group by: cannot take a sum, mean or median of date column '%s'",
                          aggs[a].col);
            return false;
        }
    }
    return true;
}

DF_API df_t *df__summarize(const df_t *df, const char *const *keys,
                           const df_agg *aggs, size_t naggs)
{
    size_t nkeys = df__count_names(keys);
    if (!df__group_validate(df, keys, nkeys, aggs, naggs))
        return NULL;

    size_t nrows = df_nrows(df);
    size_t nout = nkeys + naggs;
    size_t *rep_row = nrows ? (size_t *)DF_MALLOC(nrows * sizeof(size_t)) : NULL;
    size_t *row_gid = nrows ? (size_t *)DF_MALLOC(nrows * sizeof(size_t)) : NULL;
    void  **keycols = (void **)DF_MALLOC(nkeys * sizeof(void *));
    void  **out     = (void **)DF_CALLOC(nout, sizeof(void *));
    df__acc *accs   = NULL;
    df_t *result    = NULL;
    size_t ngroups  = 0;

    if ((nrows && (!rep_row || !row_gid)) || !keycols || !out)
        goto done;

    for (size_t k = 0; k < nkeys; k++)
        keycols[k] = df->cols[df__agg_find_col(df, keys[k])];
    if (!df__group_rows(keycols, nkeys, nrows, row_gid, rep_row, &ngroups)) {
        df__set_error("out of memory");
        goto done;
    }

    if (ngroups > 0) {
        if (ngroups > SIZE_MAX / naggs)
            goto done;
        accs = (df__acc *)DF_CALLOC(ngroups * naggs, sizeof(df__acc));
        if (!accs)
            goto done;
    }

    for (size_t k = 0; k < nkeys; k++) {
        out[k] = df__gather_col(keycols[k], rep_row, ngroups, keys[k]);
        if (!out[k])
            goto done;
    }

    for (size_t a = 0; a < naggs; a++) {
        const void *src = aggs[a].col ? df->cols[df__agg_find_col(df, aggs[a].col)] : NULL;
        df__acc *cur = accs ? &accs[a * ngroups] : NULL;

        /* An integer or date column gives an exact integer result. The min or max of a
         * date column is a date. */
        df_agg agg = aggs[a];
        if (src && df__col_is_int(src)) {
            if (agg.op == DF_AGG_SUM) agg.op = DF__AGG_SUM_INT;
            if (agg.op == DF_AGG_MIN) agg.op = DF__AGG_MIN_INT;
            if (agg.op == DF_AGG_MAX) agg.op = DF__AGG_MAX_INT;
        }
        if (ngroups > 0) {
            bool done_ok = agg.op == DF_AGG_MEDIAN
                         ? df__acc_median(cur, ngroups, src, row_gid, nrows)
                         : agg.op == DF_AGG_NUNIQUE
                         ? df__acc_nunique(cur, keycols, nkeys, src, row_gid, nrows)
                         : df__acc_column(cur, &agg, src, row_gid, nrows);
            if (!done_ok)
                goto done;
        }

        out[nkeys + a] = df__agg_build_col(&agg, cur, ngroups, src);
        if (!out[nkeys + a]) 
            goto done;
    }

    result = df__from_cols(out, nout);   /* frees the columns on failure */
    DF_FREE(out);
    out = NULL;

done:
    for (size_t i = 0; out && i < nout; i++)
        df__col_free(out[i]);
    DF_FREE(out); DF_FREE(keycols); DF_FREE(accs);
    DF_FREE(row_gid); DF_FREE(rep_row);

    return result;
}

DF_API bool df__groupby(df_t *df, const char *key_col, const df_agg *aggs, size_t naggs)
{
    const char *keys[] = { key_col, NULL };
    df_t *next = df__summarize(df, keys, aggs, naggs);
    if (!next) {
        df__fail(df);
        return false;
    }

    for (size_t c = 0; c < df->ncols; c++) 
        df__col_free(df->cols[c]);

    DF_FREE(df->cols);
    df->cols     = next->cols;
    df->ncols    = next->ncols;
    df->cols_cap = next->cols_cap;
    DF_FREE(next);

    return true;
}


static bool df__keys_have_null(void *const *keys, size_t nkeys, size_t r)
{
    for (size_t k = 0; k < nkeys; k++) {
        if (df_is_null(keys[k], r))
            return true;
    }
    return false;
}

/* The matched row numbers of both sides, side by side. */
typedef struct {
    size_t *l, *r;
    size_t  len, cap;
} df__pairs;

static bool df__pairs_grow(df__pairs *p, size_t need)
{
    size_t cap = df__grow_cap(p->cap, need, DF__PAIRS_INIT_CAP);
    if (cap > SIZE_MAX / sizeof(size_t))
        return false;

    size_t *l = (size_t *)DF_REALLOC(p->l, cap * sizeof(size_t));
    if (!l)
        return false;
    p->l = l;

    size_t *r = (size_t *)DF_REALLOC(p->r, cap * sizeof(size_t));
    if (!r)
        return false;
    p->r = r;

    p->cap = cap;
    return true;
}

static inline bool df__pairs_add(df__pairs *p, size_t l, size_t r)
{
    if (p->len == p->cap && !df__pairs_grow(p, p->len + 1))
        return false;

    p->l[p->len] = l;
    p->r[p->len] = r;
    p->len++;
    return true;
}

/* Hash table of the right side: head[bucket] starts a chain through next_row. */
typedef struct {
    size_t *head, *next_row;
    size_t  mask;
} df__table;

typedef struct {
    void *const    *lkeys;
    void *const    *rkeys;
    size_t          nkeys;
    const uint64_t *lplain;
    const uint64_t *rplain;
    bool            plain;
    df_join_how     how;
} df__probe_ctx;

static bool df__join_probe_row(const df__probe_ctx *ctx, const df__table *t,
                               size_t l, uint64_t hash, df__pairs *out)
{
    bool matched = false;
    bool only_ask = ctx->how == DF_JOIN_SEMI || ctx->how == DF_JOIN_ANTI;

    if (!df__keys_have_null(ctx->lkeys, ctx->nkeys, l)) {
        size_t bucket = (size_t)hash & t->mask;
        for (size_t r = t->head[bucket]; r != SIZE_MAX; r = t->next_row[r]) {
            bool eq = ctx->plain
                ? ctx->lplain[l] == ctx->rplain[r]
                : df__keys_eq(ctx->lkeys, l, ctx->rkeys, r, ctx->nkeys);
            if (!eq)
                continue;
            matched = true;
            if (only_ask)
                break;                       /* one match is enough */
            if (!df__pairs_add(out, l, r))
                return false;
        }
    }

    bool keep = ctx->how == DF_JOIN_SEMI ? matched
              : (ctx->how == DF_JOIN_LEFT || ctx->how == DF_JOIN_ANTI) && !matched;
    if (keep && !df__pairs_add(out, l, SIZE_MAX))
        return false;
    return true;
}

static bool df__join_probe(void *const *lkeys, void *const *rkeys, size_t nkeys, size_t lnrows,
                           const df__table *t, df_join_how how, df__pairs *out)
{
    const uint64_t *lplain = df__plain_key(lkeys, nkeys);
    const uint64_t *rplain = df__plain_key(rkeys, nkeys);
    /* Equal bits mean equal values only if both sides are signed, or both unsigned. */
    bool plain = lplain && rplain && df__hdr(lkeys[0])->is_uns == df__hdr(rkeys[0])->is_uns;
    df__probe_ctx ctx = { lkeys, rkeys, nkeys, lplain, rplain, plain, how };
    uint64_t hashes[DF__BATCH];

    for (size_t from = 0; from < lnrows; from += DF__BATCH) {
        size_t n = lnrows - from < DF__BATCH ? lnrows - from : DF__BATCH;
        df__keys_hash_batch(lkeys, nkeys, from, n, hashes);

        for (size_t i = 0; i < n; i++) {
            if (!df__join_probe_row(&ctx, t, from + i, hashes[i], out))
                return false;
        }
    }
    return true;
}

/* Chain the right rows into the table. Going backwards keeps each chain in row
 * order. Rows with a null key are left out: null never matches. */
static void df__join_build(void *const *rkeys, size_t nkeys, size_t rnrows, df__table *t)
{
    uint64_t hashes[DF__BATCH];

    for (size_t i = 0; i <= t->mask; i++)
        t->head[i] = SIZE_MAX;

    for (size_t end = rnrows; end > 0;) {
        size_t from = end > DF__BATCH ? end - DF__BATCH : 0;
        df__keys_hash_batch(rkeys, nkeys, from, end - from, hashes);

        for (size_t r = end; r-- > from;) {
            if (df__keys_have_null(rkeys, nkeys, r))
                continue;
            size_t b = (size_t)hashes[r - from] & t->mask;
            t->next_row[r] = t->head[b];
            t->head[b] = r;
        }
        end = from;
    }
}

/* For an outer join: add the right rows that no left row matched. */
static bool df__pairs_add_unmatched(df__pairs *p, size_t rnrows)
{
    uint8_t *seen = (uint8_t *)DF_CALLOC(rnrows ? rnrows : 1, 1);
    if (!seen)
        return false;

    for (size_t i = 0; i < p->len; i++) {
        if (p->r[i] != SIZE_MAX)
            seen[p->r[i]] = 1;
    }

    bool ok = true;
    for (size_t r = 0; ok && r < rnrows; r++) {
        if (!seen[r])
            ok = df__pairs_add(p, SIZE_MAX, r);
    }

    DF_FREE(seen);
    return ok;
}

static bool df__join_copy_int_key(char *to, const df_col_hdr *h,
                                  const char *from, const df_col_hdr *rh)
{
    bool neg = !rh->is_uns && df__load_i64(from, rh->elem_size) < 0;
    uint64_t v = rh->is_uns ? df__load_u64(from, rh->elem_size)
                            : (uint64_t)df__load_i64(from, rh->elem_size);
    unsigned bits = (unsigned)h->elem_size * 8 - (h->is_uns ? 0 : 1);
    uint64_t max = h->type == DF_T_BOOL ? 1 : bits >= 64 ? UINT64_MAX : (1ULL << bits) - 1;
    bool fits = neg ? !h->is_uns && (int64_t)v >= -(int64_t)max - 1 : v <= max;
    if (!fits) {
        df__set_error("df_join: a right key does not fit the type of column '%s'",
                      h->name ? h->name : "");
        return false;
    }
    memcpy(to, &v, h->elem_size);   /* the low bytes (little-endian) */
    return true;
}

/* In a right or outer join, a row with no left side takes its key from the
 * right. The two key columns can be integers of different widths. */
static bool df__join_fill_key(void *key, const void *rkey, const df__pairs *p)
{
    df_col_hdr *h = df__hdr(key);
    const df_col_hdr *rh = df__hdr(rkey);
    bool same = h->type == rh->type && h->elem_size == rh->elem_size;

    for (size_t i = 0; i < p->len; i++) {
        size_t r = p->r[i];
        if ((h->valid && h->valid[i]) || p->l[i] != SIZE_MAX || r == SIZE_MAX
            || df_is_null(rkey, r))
            continue;                       /* the gathered value is already right */

        char *to = (char *)key + i * h->elem_size;
        const char *from = (const char *)rkey + r * rh->elem_size;

        if (h->own_ptrs) {
            *(char **)to = df__str_retain(*(char *const *)from);
        } else if (same) {
            memcpy(to, from, h->elem_size);
        } else if (!df__join_copy_int_key(to, h, from, rh)) {
            return false;
        }

        h->valid[i] = 1;
        if (h->null_count > 0)
            h->null_count--;
    }
    return true;
}

static bool df__join_name_taken(void *const *cols, size_t ncols, const char *name)
{
    for (size_t c = 0; c < ncols; c++) {
        const char *other = df_col_name(cols[c]);
        if (other && strcmp(other, name) == 0)
            return true;
    }
    return false;
}

/* Keep the right name if it is free. Otherwise add _right, _right2, _right3, ... */
static char *df__join_right_name(void *const *done, size_t ndone, const char *rname)
{
    if (!rname) rname = "";

    size_t cap = strlen(rname) + 32;
    char *s = (char *)DF_MALLOC(cap);
    if (!s) return NULL;

    snprintf(s, cap, "%s", rname);
    for (size_t i = 1; *rname && df__join_name_taken(done, ndone, s); i++) {
        if (i == 1)
            snprintf(s, cap, "%s_right", rname);
        else
            snprintf(s, cap, "%s_right%zu", rname, i);
    }
    return s;
}

static bool df__join_resolve_keys(const df_t *left, const df_t *right,
                                  const char *const *keys, size_t nkeys,
                                  void **lkeys, void **rkeys, bool *is_key)
{
    for (size_t i = 0; i < nkeys; i++) {
        size_t li = df__agg_find_col(left, keys[i]);
        size_t ri = df__agg_find_col(right, keys[i]);
        if (li == SIZE_MAX || ri == SIZE_MAX) {
            df__set_error("df_join: both dataframes need a column '%s'", keys[i]);
            return false;
        }
        if (is_key[ri]) {
            df__set_error("df_join: duplicate key '%s'", keys[i]);
            return false;
        }

        const df_col_hdr *lh = df__hdr(left->cols[li]);
        const df_col_hdr *rh = df__hdr(right->cols[ri]);
        if (!lh->time_kind != !rh->time_kind) {
            df__set_error("df_join: key '%s' is a date on one side only", keys[i]);
            return false;
        }

        bool same = lh->type == rh->type && lh->elem_size == rh->elem_size;
        if (!same && !(df__key_is_int(lh) && df__key_is_int(rh))) {
            df__set_error("df_join: key '%s' has a different type on each side", keys[i]);
            return false;
        }

        lkeys[i] = left->cols[li];
        rkeys[i] = right->cols[ri];
        is_key[ri] = true;
    }
    return true;
}

static bool df__join_fill_left_key(void *out_col, const void *left_col,
                                   void *const *lkeys, void *const *rkeys, size_t nkeys,
                                   const df__pairs *pairs)
{
    if (!df__hdr(out_col)->valid)
        return true;

    for (size_t i = 0; i < nkeys; i++) {
        if (lkeys[i] == left_col)
            return df__join_fill_key(out_col, rkeys[i], pairs);
    }
    return true;
}

DF_API df_t *df__join_on(const df_t *left, const df_t *right,
                         const char *const *keys, df_join_how how)
{
    size_t nkeys = df__count_names(keys);
    if (!left || !right || nkeys == 0) {
        df__set_error("df_join: needs two dataframes and a key");
        return NULL;
    }
    if ((unsigned)how > DF_JOIN_ANTI) {
        df__set_error("df_join: unknown kind of join");
        return NULL;
    }

    /* The table is built on one side and probed with the other. A right join
     * probes with the right rows, so its output follows their order. */
    bool swapped = how == DF_JOIN_RIGHT;
    bool left_only = how == DF_JOIN_SEMI || how == DF_JOIN_ANTI;
    size_t rnrows = df_nrows(swapped ? left : right);        /* the rows in the table */
    if (rnrows > SIZE_MAX / 2 || left->ncols > SIZE_MAX - right->ncols) {
        df__set_error("out of memory");
        return NULL;
    }
    size_t ht_cap = df__next_pow2(rnrows * 2);
    if (ht_cap == 0 || ht_cap > SIZE_MAX / sizeof(size_t)) {
        df__set_error("out of memory");
        return NULL;
    }
    size_t out_cols = left->ncols + right->ncols;

    void  **lkeys    = (void **)DF_MALLOC(nkeys * sizeof(void *));
    void  **rkeys    = (void **)DF_MALLOC(nkeys * sizeof(void *));
    bool   *is_key   = (bool *)DF_CALLOC(right->ncols ? right->ncols : 1, sizeof(bool));
    size_t *head     = (size_t *)DF_MALLOC(ht_cap * sizeof(size_t));
    size_t *next_row = rnrows ? (size_t *)DF_MALLOC(rnrows * sizeof(size_t)) : NULL;
    void  **out      = (void **)DF_CALLOC(out_cols ? out_cols : 1, sizeof(void *));
    df__pairs pairs  = {0};
    df_t   *res      = NULL;
    size_t  k        = 0;

    if (!lkeys || !rkeys || !is_key || !head || (rnrows && !next_row) || !out)
        goto done;

    if (!df__join_resolve_keys(left, right, keys, nkeys, lkeys, rkeys, is_key))
        goto done;

    df__table table = { head, next_row, ht_cap - 1 };
    void **built = swapped ? lkeys : rkeys, **probed = swapped ? rkeys : lkeys;
    df__join_build(built, nkeys, rnrows, &table);

    df_join_how probe_how = swapped || how == DF_JOIN_OUTER ? DF_JOIN_LEFT : how;
    if (!df__join_probe(probed, built, nkeys, df_len(probed[0]), &table, probe_how, &pairs)
        || (how == DF_JOIN_OUTER && !df__pairs_add_unmatched(&pairs, df_nrows(right)))) {
        df__set_error("out of memory");
        goto done;
    }
    if (swapped) {
        size_t *swap = pairs.l; pairs.l = pairs.r; pairs.r = swap;
    }

    size_t nout = pairs.len;
    bool fill_keys = how == DF_JOIN_RIGHT || how == DF_JOIN_OUTER;

    for (size_t c = 0; c < left->ncols; c++) {
        out[k] = df__gather_col(left->cols[c], pairs.l, nout, NULL);
        if (!out[k++])
            goto done;
        if (fill_keys
            && !df__join_fill_left_key(out[k - 1], left->cols[c], lkeys, rkeys, nkeys, &pairs))
            goto done;
    }

    for (size_t c = 0; !left_only && c < right->ncols; c++) {
        if (is_key[c])
            continue;
        char *rname = df__join_right_name(out, k, df_col_name(right->cols[c]));
        if (!rname)
            goto done;
        out[k] = df__gather_col(right->cols[c], pairs.r, nout, rname);
        DF_FREE(rname);
        if (!out[k++])
            goto done;
    }

    res = df__from_cols(out, k);   /* frees the columns on failure */
    DF_FREE(out);
    out = NULL;

done:
    for (size_t i = 0; out && i < out_cols; i++)
        df__col_free(out[i]);
    DF_FREE(out);
    DF_FREE(pairs.l); DF_FREE(pairs.r);
    DF_FREE(next_row); DF_FREE(head);
    DF_FREE(is_key); DF_FREE(lkeys); DF_FREE(rkeys);

    return res;
}

DF_API df_t *df_join(const df_t *left, const df_t *right,
                     const char *key_col, df_join_how how)
{
    const char *keys[] = { key_col, NULL };
    return df__join_on(left, right, keys, how);
}

DF_API bool df_fill_null_from(df_t *df, const char *target, const char *source)
{
    size_t t = df__agg_find_col(df, target), s = df__agg_find_col(df, source);
    if (t == SIZE_MAX || s == SIZE_MAX) {
        df__set_error("df_fill_null_from: no column '%s'",
                      t == SIZE_MAX ? (target ? target : "(null)") : (source ? source : "(null)"));
        df__fail(df);
        return false;
    }

    void *to = df->cols[t];
    const void *from = df->cols[s];
    df_col_hdr *h = df__hdr(to);
    const df_col_hdr *fh = df__hdr(from);
    bool same = h->type == fh->type && h->elem_size == fh->elem_size
             && h->own_ptrs == fh->own_ptrs && h->time_kind == fh->time_kind;
    bool to_float = h->is_flt && df__col_is_num(from) && !fh->time_kind;
    if (!same && !to_float) {
        df__set_error("df_fill_null_from: '%s' and '%s' have different types", target, source);
        df__fail(df);
        return false;
    }

    for (size_t r = 0; h->null_count && r < h->len; r++) {
        if (!df_is_null(to, r) || df_is_null(from, r))
            continue;

        char *out = (char *)to + r * h->elem_size;
        if (h->own_ptrs) {
            *(char **)out = df__str_retain(((char *const *)from)[r]);
        } else if (same) {
            memcpy(out, (const char *)from + r * h->elem_size, h->elem_size);
        } else if (h->elem_size == 8) {
            *(double *)(void *)out = df__col_val_f64(from, r);
        } else {
            *(float *)(void *)out = (float)df__col_val_f64(from, r);
        }
        h->valid[r] = 1;
        h->null_count--;
    }
    return true;
}

DF_API bool df_round(df_t *df, int decimals)
{
    if (!df || decimals < 0 || decimals > 15) {
        df__set_error("df_round: needs a dataframe and 0 to 15 decimals");
        df__fail(df);
        return false;
    }

    double scale = 1.0;
    for (int i = 0; i < decimals; i++)
        scale *= 10.0;

    for (size_t c = 0; c < df->ncols; c++) {
        const df_col_hdr *h = df__hdr(df->cols[c]);
        if (!h->is_flt)
            continue;

        for (size_t r = 0; r < h->len; r++) {
            if (df_is_null(df->cols[c], r))
                continue;
            double v = df__col_val_f64(df->cols[c], r);
            double x = v * scale;
            /* Above 2^52 a double has no decimals left; NaN and inf stay. */
            if (!(x > -4503599627370496.0 && x < 4503599627370496.0))
                continue;

            double whole = (double)(int64_t)x, part = x - whole;
            if (part >= 0.5) whole += 1;
            if (part <= -0.5) whole -= 1;
            if (whole == 0) whole = x * 0.0;        /* -0.001 rounds to -0.0, as round() does */

            if (h->elem_size == 8)
                ((double *)df->cols[c])[r] = whole / scale;
            else
                ((float *)df->cols[c])[r] = (float)(whole / scale);
        }
    }
    return true;
}

DF_API size_t df_col_nunique(const void *col)
{
    if (!col) {
        df__set_error("df_col_nunique: no column");
        return 0;
    }

    size_t n = df__hdr(col)->len, ngroups = 0, count = 0;
    if (n == 0)
        return 0;

    void *key = (void *)col;
    size_t *gid = (size_t *)DF_MALLOC(n * sizeof(size_t));
    size_t *rep = (size_t *)DF_MALLOC(n * sizeof(size_t));
    if (gid && rep && df__group_rows(&key, 1, n, gid, rep, &ngroups)) {
        for (size_t g = 0; g < ngroups; g++)
            count += !df_is_null(col, rep[g]);
    } else {
        df__set_error("df_col_nunique: out of memory");
    }

    DF_FREE(gid);
    DF_FREE(rep);
    return count;
}
