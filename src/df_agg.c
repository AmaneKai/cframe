#include "df_api.h"
#include "df_internal.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static bool df__col_is_num(const void *col)
{
    if (!col) 
        return false;

    const df_col_hdr *h = df__hdr(col);
    if (h->own_ptrs) 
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

DF_API void df_describe(const df_t *df)
{
    if (!df || df->ncols == 0) {
        puts("[empty dataframe]");
        return;
    }

    const char **names = NULL;
    int64_t *count = NULL, *nulls = NULL;
    double  *mean = NULL, *std = NULL, *lo = NULL, *hi = NULL;
    bool ok = true;

    for (size_t c = 0; ok && c < df->ncols; c++) {
        const void *col = df->cols[c];
        size_t nc = df_null_count(col);
        size_t vc = df_len(col) - nc;
        const char *cname = df_col_name(col);

        ok = df_push(names, cname ? cname : "")
          && df_push(count, (int64_t)vc)
          && df_push(nulls, (int64_t)nc);

        if (ok && df__col_is_num(col) && vc > 0) {
            double sd = df_col_std(col);
            ok = df_push(mean, df_col_mean(col))
              && (sd == sd ? df_push(std, sd) : df_push_null(std))
              && df_push(lo,   df_col_min(col))
              && df_push(hi,   df_col_max(col));
        } else if (ok) {
            ok = df_push_null(mean) && df_push_null(std)
              && df_push_null(lo)   && df_push_null(hi);
        }
    }

    df_t *summary = ok ? df_new() : NULL;
    if (summary && df_add(summary, "column", names) && df_add(summary, "count", count)
                && df_add(summary, "nulls",  nulls) && df_add(summary, "mean",  mean)
                && df_add(summary, "std",    std)   && df_add(summary, "min",   lo)
                && df_add(summary, "max",    hi)) {
        df_print(summary, 0);
        df_free(summary);
        return;
    }

    df_free(summary);
    if (names && !df__hdr(names)->in_frame) 
        df_col_free(names);
    if (count && !df__hdr(count)->in_frame) 
        df_col_free(count);
    if (nulls && !df__hdr(nulls)->in_frame) 
        df_col_free(nulls);
    if (mean  && !df__hdr(mean)->in_frame)  
        df_col_free(mean);
    if (std   && !df__hdr(std)->in_frame)   
        df_col_free(std);
    if (lo    && !df__hdr(lo)->in_frame)    
        df_col_free(lo);
    if (hi    && !df__hdr(hi)->in_frame)    
        df_col_free(hi);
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
        .is_flt = sh->is_flt, .is_uns = sh->is_uns,
    };

    for (size_t i = 0; i < count; i++) {
        size_t r = indices[i];
        void *next = NULL;

        if (r == SIZE_MAX || df_is_null(src, r)) {
            next = df__col_push_null(dst, sh->elem_size);
        } else if (sh->own_ptrs) {
            next = df__col_push_str((char **)dst, ((const char *const *)src)[r]);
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

typedef struct {
    size_t count;
    double sum;
    double min_v;
    double max_v;
} df__acc;

static size_t df__ht_group(size_t *slots, size_t mask, size_t *rep_row,
                           size_t *ngroups, const void *key_col, size_t row)
{
    size_t pos = (size_t)df__key_hash(key_col, row) & mask;
    while (slots[pos] != SIZE_MAX) {
        size_t gid = slots[pos];
        if (df__key_eq(key_col, rep_row[gid], key_col, row))
            return gid;

        pos = (pos + 1) & mask;
    }

    size_t gid = (*ngroups)++;
    slots[pos]   = gid;
    rep_row[gid] = row;

    return gid;
}

static void df__acc_column(df__acc *accs, size_t ngroups, const df_agg *agg,
                           const void *src, const size_t *row_gid, size_t nrows)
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

    (void)ngroups;
}

static void *df__agg_build_col(const df_agg *agg, const df__acc *accs, size_t ngroups)
{
    if (agg->op == DF_AGG_COUNT) {
        int64_t *col = (int64_t *)df__col_grow(NULL, ngroups, sizeof(int64_t));
        if (!col) 
            return NULL;

        df__hdr(col)->type = df__type((int64_t)0);
        for (size_t g = 0; g < ngroups; g++) 
            col[g] = (int64_t)accs[g].count;

        df__hdr(col)->len  = ngroups;
        df__hdr(col)->name = df__strdup(agg->alias);
        if (!df__hdr(col)->name) { 
            df__col_free(col); 
            return NULL; 
        }

        return col;
    }

    double *col = (double *)df__col_grow(NULL, ngroups, sizeof(double));
    if (!col) return NULL;

    df__hdr(col)->type   = df__type((double)0);
    df__hdr(col)->is_flt = true;

    for (size_t g = 0; g < ngroups; g++) {
        if (agg->op != DF_AGG_SUM && accs[g].count == 0) {
            double *next = (double *)df__col_push_null(col, sizeof(double));
            if (!next) { 
                df__col_free(col); 
                return NULL; 
            }

            col = next;
            continue;
        }

        double val = agg->op == DF_AGG_SUM  ? accs[g].sum
                   : agg->op == DF_AGG_MEAN ? accs[g].sum / (double)accs[g].count
                   : agg->op == DF_AGG_MIN  ? accs[g].min_v
                                            : accs[g].max_v;
        col = (double *)df__col_grow(col, df_len(col) + 1, sizeof(double));
        col[df__hdr(col)->len++] = val;
    }

    df__hdr(col)->name = df__strdup(agg->alias);
    if (!df__hdr(col)->name) { 
        df__col_free(col); 
        return NULL; 
    }

    return col;
}

static bool df__groupby_validate(const df_t *df, const char *key_col,
                                 const df_agg *aggs, size_t naggs, size_t *key_idx)
{
    if (!df || !key_col || !aggs || naggs == 0) 
        return false;

    *key_idx = df__agg_find_col(df, key_col);
    if (*key_idx == SIZE_MAX) {
        df__set_error("df_groupby: no column '%s'", key_col);
        return false;
    }

    for (size_t a = 0; a < naggs; a++) {
        if (!aggs[a].alias) 
            return false;

        if (aggs[a].op == DF_AGG_COUNT && !aggs[a].col) 
            continue;

        size_t ci = df__agg_find_col(df, aggs[a].col);
        if (ci == SIZE_MAX) {
            df__set_error("df_groupby: no column '%s'", aggs[a].col ? aggs[a].col : "(null)");
            return false;
        }

        if (aggs[a].op != DF_AGG_COUNT && !df__col_is_num(df->cols[ci])) {
            df__set_error("df_groupby: column '%s' is not numeric", aggs[a].col);
            return false;
        }
    }
    return true;
}

DF_API bool df__groupby(df_t *df, const char *key_col, const df_agg *aggs, size_t naggs)
{
    size_t key_idx = SIZE_MAX;
    if (!df__groupby_validate(df, key_col, aggs, naggs, &key_idx)) {
        df__fail(df);
        return false;
    }

    size_t nrows = df_nrows(df);
    size_t ht_cap = df__next_pow2(nrows * 2);
    size_t *slots   = (size_t *)DF_MALLOC(ht_cap * sizeof(size_t));
    size_t *rep_row = nrows ? (size_t *)DF_MALLOC(nrows * sizeof(size_t)) : NULL;
    size_t *row_gid = nrows ? (size_t *)DF_MALLOC(nrows * sizeof(size_t)) : NULL;
    void  **out     = (void **)DF_CALLOC(1 + naggs, sizeof(void *));
    df__acc *accs   = NULL;

    if (!slots || (nrows && (!rep_row || !row_gid)) || !out)
        goto fail;

    for (size_t i = 0; i < ht_cap; i++) 
        slots[i] = SIZE_MAX;

    size_t ngroups = 0;
    for (size_t r = 0; r < nrows; r++)
        row_gid[r] = df__ht_group(slots, ht_cap - 1, rep_row, &ngroups, df->cols[key_idx], r);

    if (ngroups > 0) {
        accs = (df__acc *)DF_CALLOC(ngroups * naggs, sizeof(df__acc));
        if (!accs) 
            goto fail;
    }

    out[0] = df__gather_col(df->cols[key_idx], rep_row, ngroups, key_col);
    if (!out[0]) 
        goto fail;

    for (size_t a = 0; a < naggs; a++) {
        const void *src = aggs[a].col ? df->cols[df__agg_find_col(df, aggs[a].col)] : NULL;
        df__acc *cur = accs ? &accs[a * ngroups] : NULL;
        if (ngroups > 0)
            df__acc_column(cur, ngroups, &aggs[a], src, row_gid, nrows);

        out[1 + a] = df__agg_build_col(&aggs[a], cur, ngroups);
        if (!out[1 + a]) 
            goto fail;
    }

    df_t *next = df__from_cols(out, 1 + naggs);
    if (!next) { 
        DF_FREE(out);
        out = NULL; 
        goto fail; 
    } /* df__from_cols already freed out[i] on error */

    for (size_t c = 0; c < df->ncols; c++) 
        df__col_free(df->cols[c]);

    DF_FREE(df->cols);
    df->cols     = next->cols;
    df->ncols    = next->ncols;
    df->cols_cap = next->cols_cap;
    DF_FREE(next);

    DF_FREE(out); DF_FREE(accs); DF_FREE(row_gid); DF_FREE(rep_row); DF_FREE(slots);

    return true;

fail:
    if (out) {
        for (size_t i = 0; i < 1 + naggs; i++) df__col_free(out[i]);
        DF_FREE(out);
    }

    DF_FREE(accs); DF_FREE(row_gid); DF_FREE(rep_row); DF_FREE(slots);
    df__fail(df);

    return false;
}


static bool df__join_probe(const void *lkey, const void *rkey,
                           const size_t *head, const size_t *next_row, size_t mask,
                           df_join_how how, size_t **l_idx, size_t **r_idx)
{
    size_t lnrows = df_len(lkey);

    for (size_t l = 0; l < lnrows; l++) {
        bool matched = false;
        if (!df_is_null(lkey, l)) {
            size_t b = (size_t)df__key_hash(lkey, l) & mask;
            for (size_t r = head[b]; r != SIZE_MAX; r = next_row[r]) {
                if (df_is_null(rkey, r) || !df__key_eq(lkey, l, rkey, r))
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

DF_API df_t *df_join(const df_t *left, const df_t *right,
                     const char *key_col, df_join_how how)
{
    size_t lkey_i = df__agg_find_col(left, key_col);
    size_t rkey_i = df__agg_find_col(right, key_col);
    if (lkey_i == SIZE_MAX || rkey_i == SIZE_MAX) {
        df__set_error("df_join: both dataframes need a column '%s'",
                      key_col ? key_col : "(null)");
        return NULL;
    }

    const df_col_hdr *lh = df__hdr(left->cols[lkey_i]);
    const df_col_hdr *rh = df__hdr(right->cols[rkey_i]);
    bool same = lh->type == rh->type && lh->elem_size == rh->elem_size;
    if (!same && !(df__key_is_int(lh) && df__key_is_int(rh))) {
        df__set_error("df_join: key '%s' has a different type on each side", key_col);
        return NULL;
    }

    size_t rnrows   = df_nrows(right);
    size_t ht_cap   = df__next_pow2(rnrows * 2);
    size_t out_cols = left->ncols + (right->ncols - 1);

    size_t *head     = (size_t *)DF_MALLOC(ht_cap * sizeof(size_t));
    size_t *next_row = rnrows ? (size_t *)DF_MALLOC(rnrows * sizeof(size_t)) : NULL;
    void  **out      = (void **)DF_CALLOC(out_cols, sizeof(void *));
    size_t *l_idx    = NULL;
    size_t *r_idx    = NULL;

    if (!head || (rnrows && !next_row) || !out)
        goto fail;

    for (size_t i = 0; i < ht_cap; i++) head[i] = SIZE_MAX;

    /* Insert right rows in reverse so chains preserve original ascending order */
    for (size_t r = rnrows; r-- > 0;) {
        if (df_is_null(right->cols[rkey_i], r)) continue;
        size_t b = (size_t)df__key_hash(right->cols[rkey_i], r) & (ht_cap - 1);
        next_row[r] = head[b];
        head[b] = r;
    }

    if (!df__join_probe(left->cols[lkey_i], right->cols[rkey_i],
                        head, next_row, ht_cap - 1, how, &l_idx, &r_idx))
        goto fail;

    size_t nout = df_len(l_idx);
    size_t k = 0;

    for (size_t c = 0; c < left->ncols; c++) {
        out[k] = df__gather_col(left->cols[c], l_idx, nout, NULL);
        if (!out[k++]) goto fail;
    }

    for (size_t c = 0; c < right->ncols; c++) {
        if (c == rkey_i) continue;
        char *rname = df__join_right_name(out, k, df_col_name(right->cols[c]));
        if (!rname) goto fail;
        out[k] = df__gather_col(right->cols[c], r_idx, nout, rname);
        DF_FREE(rname);
        if (!out[k++]) goto fail;
    }

    df_t *res = df__from_cols(out, out_cols);
    if (!res) { DF_FREE(out); out = NULL; goto fail; }

    DF_FREE(out); df_col_free(l_idx); df_col_free(r_idx);
    DF_FREE(next_row); DF_FREE(head);
    return res;

fail:
    if (out) {
        for (size_t i = 0; i < out_cols; i++) df__col_free(out[i]);
        DF_FREE(out);
    }
    df_col_free(l_idx); df_col_free(r_idx);
    DF_FREE(next_row); DF_FREE(head);
    return NULL;
}
