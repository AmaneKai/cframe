#include "df_api.h"
#include "df_internal.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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

    uint64_t b;
    memcpy(&b, &x, 8);
    b = (b >> 1) + (0x3FF0000000000000ULL >> 1);
    double g;
    memcpy(&g, &b, 8);

    for (int i = 0; i < 8; i++)
        g = 0.5 * (g + x / g);

    return g;
}

DF_API double df_col_sum(const void *col)
{
    if (!df__col_is_num(col))
        return 0.0;

    double sum = 0.0;
    size_t len = df_len(col);
    for (size_t r = 0; r < len; r++) {
        if (df_is_null(col, r))
            continue;

        double v = df__col_val_f64(col, r);
        if (v == v)
            sum += v;
    }

    return sum;
}

DF_API double df_col_mean(const void *col)
{
    if (!df__col_is_num(col))
        return (double)NAN;

    double sum = 0.0;
    size_t n = 0, len = df_len(col);
    for (size_t r = 0; r < len; r++) {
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

DF_API double df_col_min(const void *col)
{
    if (!df__col_is_num(col))
        return (double)NAN;

    double best = 0.0;
    bool found = false;
    size_t len = df_len(col);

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

DF_API double df_col_max(const void *col)
{
    if (!df__col_is_num(col))
        return (double)NAN;

    double best = 0.0;
    bool found = false;
    size_t len = df_len(col);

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

DF_API double df_col_std(const void *col)
{
    if (!df__col_is_num(col))
        return (double)NAN;

    double mean = 0.0, m2 = 0.0;
    size_t n = 0, len = df_len(col);

    for (size_t r = 0; r < len; r++) {
        if (df_is_null(col, r)) 
            continue;

        double v = df__col_val_f64(col, r);
        if (v != v)
            continue;
        n++;

        double delta = v - mean;
        mean += delta / (double)n;
        m2   += delta * (v - mean);
    }

    /* Sample standard deviation (divide by n - 1), as pandas and polars do. */
    return n > 1 ? df__sqrt(m2 / (double)(n - 1)) : (double)NAN;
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

/* op is DF_AGG_SUM_INT, DF_AGG_MIN_INT or DF_AGG_MAX_INT. */
static bool df__col_int_stat(const void *col, df_agg_op op, int64_t *out)
{
    if (!df__col_is_int(col) || !out) {
        df__set_error("this function needs an integer column");
        return false;
    }

    int64_t acc = 0, v = 0;
    size_t n = 0;
    for (size_t r = 0; r < df_len(col); r++) {
        if (df_is_null(col, r))
            continue;
        if (!df__col_val_i64(col, r, &v) || (op == DF_AGG_SUM_INT && !df__add_i64(&acc, v))) {
            df__set_error("integer overflow");
            return false;
        }
        if (op != DF_AGG_SUM_INT && (n == 0 || (op == DF_AGG_MIN_INT ? v < acc : v > acc)))
            acc = v;
        n++;
    }

    if (n == 0 && op != DF_AGG_SUM_INT) {
        df__set_error("the column has no values");
        return false;
    }

    *out = acc;
    return true;
}

DF_API bool df_col_sum_int(const void *col, int64_t *out) { return df__col_int_stat(col, DF_AGG_SUM_INT, out); }
DF_API bool df_col_min_int(const void *col, int64_t *out) { return df__col_int_stat(col, DF_AGG_MIN_INT, out); }
DF_API bool df_col_max_int(const void *col, int64_t *out) { return df__col_int_stat(col, DF_AGG_MAX_INT, out); }

typedef struct {
    size_t n;                 /* values that are not null or NaN */
    double mean, std, min, max;
} df__stats;

/* The same arithmetic as df_col_mean, df_col_std, df_col_min and df_col_max,
 * in one pass. */
static df__stats df__col_stats(const void *col)
{
    const df_col_hdr *h = df__hdr(col);
    size_t len = h->len;
    double sum = 0.0, welford = 0.0, m2 = 0.0, lo = 0.0, hi = 0.0;
    size_t n = 0;
    bool plain_f64 = h->is_flt && h->elem_size == 8;
    bool plain_i64 = !h->is_flt && !h->is_uns && h->elem_size == 8;

#define DF__STATS_LOOP(LOAD)                                    \
    for (size_t r = 0; r < len; r++) {                          \
        if (h->valid && !h->valid[r])                           \
            continue;                                           \
        double v = (LOAD);                                      \
        if (v != v)                                             \
            continue;                                           \
        n++;                                                    \
        sum += v;                                               \
        double delta = v - welford;                             \
        welford += delta / (double)n;                           \
        m2 += delta * (v - welford);                            \
        if (n == 1 || v < lo) lo = v;                           \
        if (n == 1 || v > hi) hi = v;                           \
    }

    if (plain_f64) {
        DF__STATS_LOOP(((const double *)col)[r])
    } else if (plain_i64) {
        DF__STATS_LOOP((double)((const int64_t *)col)[r])
    } else {
        DF__STATS_LOOP(df__col_val_f64(col, r))
    }
#undef DF__STATS_LOOP

    df__stats s = { n, (double)NAN, (double)NAN, (double)NAN, (double)NAN };
    if (n) {
        s.mean = sum / (double)n;
        s.min = lo;
        s.max = hi;
    }
    if (n > 1)
        s.std = df__sqrt(m2 / (double)(n - 1));
    return s;
}

/* One min or max cell of df_describe, when the table has date columns. */
static bool df__describe_text(char ***out, const void *col, double v)
{
    char buf[400];
    if (df__hdr(col)->time_kind)
        df__format_time(buf, sizeof(buf), (int64_t)v, df__hdr(col)->time_kind);
    else {
        /* The same rule as df_print uses for floats. */
        double mag = v < 0 ? -v : v;
        const char *fmt = mag >= 1e15 ? "%.6g" : (mag > 0 && mag < 0.01) ? "%.3g" : "%.2f";
        snprintf(buf, sizeof(buf), fmt, v);
    }

    return df_push(*out, buf);
}

static int df__cmp_f64(const void *a, const void *b)
{
    double x = *(const double *)a, y = *(const double *)b;
    return (x > y) - (x < y);
}

/* Reorder v so that v[k] is the value that a sort would put there, with no larger
 * value before it. v holds no NaN. After too many bad pivots, sort the rest. */
static void df__select_k(double *v, size_t n, size_t k)
{
    size_t lo = 0, hi = n - 1;
    int rounds = 128;

    while (hi - lo > 16) {
        if (--rounds == 0)
            break;

        double a = v[lo], b = v[lo + (hi - lo) / 2], c = v[hi];
        double pivot = a < b ? (b < c ? b : (a < c ? c : a)) : (a < c ? a : (b < c ? c : b));

        /* Three parts: less, equal, greater. Many equal values cost one round. */
        size_t lt = lo, i = lo, gt = hi + 1;
        while (i < gt) {
            double x = v[i];
            if (x < pivot) {
                v[i++] = v[lt];
                v[lt++] = x;
            } else if (x > pivot) {
                v[i] = v[--gt];
                v[gt] = x;
            } else {
                i++;
            }
        }

        if (k < lt)
            hi = lt - 1;
        else if (k >= gt)
            lo = gt;
        else
            return;
    }

    qsort(v + lo, hi - lo + 1, sizeof(double), df__cmp_f64);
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
    return v[k] + frac * (next - v[k]);
}

DF_API double df_col_quantile(const void *col, double q)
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

DF_API double df_col_median(const void *col)
{
    return df_col_quantile(col, 0.5);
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
        if (has)
            st = df__col_stats(col);

        /* A date has a first and a last value, but no mean or std. */
        if (ok && has && !is_date) {
            double sd = st.std;
            ok = df_push(mean, st.mean)
              && (sd == sd ? df_push(std, sd) : df_push_null(std));
        } else if (ok) {
            ok = df_push_null(mean) && df_push_null(std);
        }

        if (ok && dates) {
            ok = has ? df__describe_text(&lo_text, col, st.min)
                    && df__describe_text(&hi_text, col, st.max)
                     : df_push_null(lo_text) && df_push_null(hi_text);
        } else if (ok) {
            ok = has ? df_push(lo, st.min) && df_push(hi, st.max)
                     : df_push_null(lo) && df_push_null(hi);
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

static uint64_t df__key_hash(const void *col, size_t r)
{
    if (df_is_null(col, r))
        return 0x9E3779B97F4A7C15ULL;

    const df_col_hdr *h = df__hdr(col);
    const char *p = (const char *)col + r * h->elem_size;

    if (h->own_ptrs) {
        const char *s = *(const char *const *)p;
        return df__fnv1a(s ? s : "", s ? strlen(s) : 0);
    }
    if (h->is_flt) {
        double v = df__load_f64(p, h->elem_size);
        if (v == 0.0) v = 0.0; /* normalize -0.0 */
        if (v != v) v = (double)NAN;
        return df__fnv1a(&v, sizeof(v));
    }
    if (df__key_is_int(h)) {
        /* Hash the value, so that every integer width gives the same hash. */
        uint64_t v = h->is_uns ? df__load_u64(p, h->elem_size)
                               : (uint64_t)df__load_i64(p, h->elem_size);
        return df__fnv1a(&v, sizeof(v));
    }
    return df__fnv1a(p, h->elem_size);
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

static size_t df__next_pow2(size_t n)
{
    size_t cap = 16;
    while (cap < n) cap *= 2;
    return cap;
}

static void *df__gather_col(const void *src, const size_t *indices, size_t count, const char *name)
{
    const df_col_hdr *sh = df__hdr(src);
    void *dst = df__col_grow(NULL, count, sh->elem_size);
    if (!dst) return NULL;

    df_col_hdr *dh = df__hdr(dst);
    *dh = (df_col_hdr){
        .cap = dh->cap, .elem_size = sh->elem_size,
        .type = sh->type, .own_ptrs = sh->own_ptrs,
        .is_flt = sh->is_flt, .is_uns = sh->is_uns, .time_kind = sh->time_kind,
    };

    for (size_t i = 0; i < count; i++) {
        size_t r = indices[i];
        void *next = NULL;

        if (r == SIZE_MAX || df_is_null(src, r)) {
            next = df__col_push_null(dst, sh->elem_size);
        } else if (sh->own_ptrs) {
            next = df__col_push_owned((char **)dst, df__str_retain(((char *const *)src)[r]));
        } else {
            next = df__col_grow(dst, df_len(dst) + 1, sh->elem_size);
            if (next) {
                memcpy((char *)next + df__hdr(next)->len * sh->elem_size,
                       (const char *)src + r * sh->elem_size, sh->elem_size);
                df__hdr(next)->len++;
            }
        }
        if (!next) { df__col_free(dst); return NULL; }
        dst = next;
    }

    const char *cname = name ? name : sh->name;
    if (cname) {
        df__hdr(dst)->name = df__strdup(cname);
        if (!df__hdr(dst)->name) { df__col_free(dst); return NULL; }
    }
    return dst;
}

/* ---------- keys of one or more columns ---------- */

static uint64_t df__keys_hash(void *const *keys, size_t nkeys, size_t r)
{
    uint64_t h = df__key_hash(keys[0], r);
    for (size_t k = 1; k < nkeys; k++)
        h = (h * 1099511628211ULL) ^ df__key_hash(keys[k], r);

    return h;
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

static size_t df__ht_group(size_t *slots, size_t mask, size_t *rep_row, size_t *ngroups,
                           void *const *keys, size_t nkeys, size_t row)
{
    size_t pos = (size_t)df__keys_hash(keys, nkeys, row) & mask;
    while (slots[pos] != SIZE_MAX) {
        size_t gid = slots[pos];
        if (df__keys_eq(keys, rep_row[gid], keys, row, nkeys))
            return gid;

        pos = (pos + 1) & mask;
    }

    size_t gid = (*ngroups)++;
    slots[pos]   = gid;
    rep_row[gid] = row;

    return gid;
}

static bool df__agg_is_int(df_agg_op op)
{
    return op == DF_AGG_SUM_INT || op == DF_AGG_MIN_INT || op == DF_AGG_MAX_INT;
}

static bool df__acc_column(df__acc *accs, const df_agg *agg, const void *src,
                           const size_t *row_gid, size_t nrows)
{
    for (size_t r = 0; r < nrows; r++) {
        df__acc *a = &accs[row_gid[r]];
        if (agg->op == DF_AGG_COUNT) {
            if (!src || !df_is_null(src, r)) 
                a->count++;

            continue;
        }

        if (df_is_null(src, r)) 
            continue;

        if (df__agg_is_int(agg->op)) {
            int64_t v = 0;
            if (!df__col_val_i64(src, r, &v)
                || (agg->op == DF_AGG_SUM_INT && !df__add_i64(&a->exact, v))) {
                df__set_error("integer overflow in '%s'", agg->alias);
                return false;
            }
            if (agg->op != DF_AGG_SUM_INT
                && (a->count == 0 || (agg->op == DF_AGG_MIN_INT ? v < a->exact : v > a->exact)))
                a->exact = v;
            a->count++;
            continue;
        }

        double v = df__col_val_f64(src, r);
        if (v != v) 
            continue;
        if (a->count == 0 || v < a->min_v) 
            a->min_v = v;
        if (a->count == 0 || v > a->max_v) 
            a->max_v = v;

        a->sum += v;
        a->count++;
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

static void *df__agg_build_col(const df_agg *agg, const df__acc *accs, size_t ngroups,
                               const void *src)
{
    bool is_i64 = agg->op == DF_AGG_COUNT || df__agg_is_int(agg->op);
    size_t esz = is_i64 ? sizeof(int64_t) : sizeof(double);

    void *col = df__col_grow(NULL, ngroups, esz);
    if (!col)
        return NULL;

    df_col_hdr *h = df__hdr(col);
    h->type = is_i64 ? df__type((int64_t)0) : df__type((double)0);
    h->is_flt = !is_i64;
    if (agg->op == DF_AGG_MIN_INT || agg->op == DF_AGG_MAX_INT)
        h->time_kind = df__hdr(src)->time_kind;

    for (size_t g = 0; g < ngroups; g++) {
        bool empty = accs[g].count == 0 && agg->op != DF_AGG_COUNT
                  && agg->op != DF_AGG_SUM && agg->op != DF_AGG_SUM_INT;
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
        if (agg->op == DF_AGG_COUNT)
            ((int64_t *)col)[at] = (int64_t)accs[g].count;
        else if (is_i64)
            ((int64_t *)col)[at] = accs[g].exact;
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

        size_t ci = df__agg_find_col(df, aggs[a].col);
        if (ci == SIZE_MAX) {
            df__set_error("group by: no column '%s'", aggs[a].col ? aggs[a].col : "(null)");
            return false;
        }
        if (aggs[a].op != DF_AGG_COUNT && !df__col_is_num(df->cols[ci])) {
            df__set_error("group by: column '%s' is not numeric", aggs[a].col);
            return false;
        }
        bool adds = aggs[a].op == DF_AGG_SUM || aggs[a].op == DF_AGG_SUM_INT
                 || aggs[a].op == DF_AGG_MEAN || aggs[a].op == DF_AGG_MEDIAN;
        if (adds && df__hdr(df->cols[ci])->time_kind) {
            df__set_error("group by: cannot take a sum, mean or median of date column '%s'", aggs[a].col);
            return false;
        }
        if (df__agg_is_int(aggs[a].op) && !df__col_is_int(df->cols[ci])) {
            df__set_error("group by: column '%s' is not an integer column", aggs[a].col);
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
    size_t ht_cap = df__next_pow2(nrows * 2);
    size_t nout = nkeys + naggs;
    size_t *slots   = (size_t *)DF_MALLOC(ht_cap * sizeof(size_t));
    size_t *rep_row = nrows ? (size_t *)DF_MALLOC(nrows * sizeof(size_t)) : NULL;
    size_t *row_gid = nrows ? (size_t *)DF_MALLOC(nrows * sizeof(size_t)) : NULL;
    void  **keycols = (void **)DF_MALLOC(nkeys * sizeof(void *));
    void  **out     = (void **)DF_CALLOC(nout, sizeof(void *));
    df__acc *accs   = NULL;
    df_t *result    = NULL;
    size_t ngroups  = 0;

    if (!slots || (nrows && (!rep_row || !row_gid)) || !keycols || !out)
        goto done;

    for (size_t k = 0; k < nkeys; k++)
        keycols[k] = df->cols[df__agg_find_col(df, keys[k])];
    for (size_t i = 0; i < ht_cap; i++) 
        slots[i] = SIZE_MAX;
    for (size_t r = 0; r < nrows; r++)
        row_gid[r] = df__ht_group(slots, ht_cap - 1, rep_row, &ngroups, keycols, nkeys, r);

    if (ngroups > 0) {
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

        /* The min or max of a date column is a date, so keep it as int64. */
        df_agg agg = aggs[a];
        if (src && df__hdr(src)->time_kind) {
            if (agg.op == DF_AGG_MIN) agg.op = DF_AGG_MIN_INT;
            if (agg.op == DF_AGG_MAX) agg.op = DF_AGG_MAX_INT;
        }
        if (ngroups > 0 && !(agg.op == DF_AGG_MEDIAN
                             ? df__acc_median(cur, ngroups, src, row_gid, nrows)
                             : df__acc_column(cur, &agg, src, row_gid, nrows)))
            goto done;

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
    DF_FREE(row_gid); DF_FREE(rep_row); DF_FREE(slots);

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

static bool df__join_probe(void *const *lkeys, void *const *rkeys, size_t nkeys, size_t lnrows,
                           const size_t *head, const size_t *next_row, size_t mask,
                           df_join_how how, size_t **l_idx, size_t **r_idx)
{
    for (size_t l = 0; l < lnrows; l++) {
        bool matched = false;
        if (!df__keys_have_null(lkeys, nkeys, l)) {
            size_t b = (size_t)df__keys_hash(lkeys, nkeys, l) & mask;
            for (size_t r = head[b]; r != SIZE_MAX; r = next_row[r]) {
                if (!df__keys_eq(lkeys, l, rkeys, r, nkeys))
                    continue;
                if (!df_push(*l_idx, l) || !df_push(*r_idx, r))
                    return false;
                matched = true;
            }
        }
        if (!matched && how == DF_JOIN_LEFT) {
            if (!df_push(*l_idx, l) || !df_push(*r_idx, SIZE_MAX))
                return false;
        }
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

DF_API df_t *df__join_on(const df_t *left, const df_t *right,
                         const char *const *keys, df_join_how how)
{
    size_t nkeys = df__count_names(keys);
    if (!left || !right || nkeys == 0) {
        df__set_error("df_join: needs two dataframes and a key");
        return NULL;
    }

    size_t rnrows = df_nrows(right);
    size_t ht_cap = df__next_pow2(rnrows * 2);
    size_t out_cols = left->ncols + right->ncols;

    void  **lkeys    = (void **)DF_MALLOC(nkeys * sizeof(void *));
    void  **rkeys    = (void **)DF_MALLOC(nkeys * sizeof(void *));
    bool   *is_key   = (bool *)DF_CALLOC(right->ncols ? right->ncols : 1, sizeof(bool));
    size_t *head     = (size_t *)DF_MALLOC(ht_cap * sizeof(size_t));
    size_t *next_row = rnrows ? (size_t *)DF_MALLOC(rnrows * sizeof(size_t)) : NULL;
    void  **out      = (void **)DF_CALLOC(out_cols ? out_cols : 1, sizeof(void *));
    size_t *l_idx    = NULL;
    size_t *r_idx    = NULL;
    df_t   *res      = NULL;
    size_t  k        = 0;

    if (!lkeys || !rkeys || !is_key || !head || (rnrows && !next_row) || !out)
        goto done;

    for (size_t i = 0; i < nkeys; i++) {
        size_t li = df__agg_find_col(left, keys[i]);
        size_t ri = df__agg_find_col(right, keys[i]);
        if (li == SIZE_MAX || ri == SIZE_MAX) {
            df__set_error("df_join: both dataframes need a column '%s'", keys[i]);
            goto done;
        }

        const df_col_hdr *lh = df__hdr(left->cols[li]);
        const df_col_hdr *rh = df__hdr(right->cols[ri]);
        if (!lh->time_kind != !rh->time_kind) {
            df__set_error("df_join: key '%s' is a date on one side only", keys[i]);
            goto done;
        }

        bool same = lh->type == rh->type && lh->elem_size == rh->elem_size;
        if (!same && !(df__key_is_int(lh) && df__key_is_int(rh))) {
            df__set_error("df_join: key '%s' has a different type on each side", keys[i]);
            goto done;
        }

        lkeys[i] = left->cols[li];
        rkeys[i] = right->cols[ri];
        is_key[ri] = true;
    }

    for (size_t i = 0; i < ht_cap; i++) head[i] = SIZE_MAX;

    /* Insert right rows in reverse so chains preserve original ascending order */
    for (size_t r = rnrows; r-- > 0;) {
        if (df__keys_have_null(rkeys, nkeys, r)) continue;
        size_t b = (size_t)df__keys_hash(rkeys, nkeys, r) & (ht_cap - 1);
        next_row[r] = head[b];
        head[b] = r;
    }

    if (!df__join_probe(lkeys, rkeys, nkeys, df_nrows(left),
                        head, next_row, ht_cap - 1, how, &l_idx, &r_idx))
        goto done;

    size_t nout = df_len(l_idx);

    for (size_t c = 0; c < left->ncols; c++) {
        out[k] = df__gather_col(left->cols[c], l_idx, nout, NULL);
        if (!out[k++]) goto done;
    }

    for (size_t c = 0; c < right->ncols; c++) {
        if (is_key[c]) continue;
        char *rname = df__join_right_name(out, k, df_col_name(right->cols[c]));
        if (!rname) goto done;
        out[k] = df__gather_col(right->cols[c], r_idx, nout, rname);
        DF_FREE(rname);
        if (!out[k++]) goto done;
    }

    res = df__from_cols(out, k);   /* frees the columns on failure */
    DF_FREE(out);
    out = NULL;

done:
    for (size_t i = 0; out && i < out_cols; i++) df__col_free(out[i]);
    DF_FREE(out);
    df_col_free(l_idx); df_col_free(r_idx);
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
