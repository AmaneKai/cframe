#include "df_api.h"
#include "df_internal.h"
#include <ctype.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

static void df__col_drop_range(void *col, size_t from, size_t to)
{
    if (!col || from >= to)
        return;

    df_col_hdr *hdr = df__hdr(col);
    for (size_t r = from; r < to; ++r) {
        bool is_valid = !hdr->valid || hdr->valid[r];

        if (hdr->own_ptrs && is_valid)
            df__str_release(((char **)col)[r]);
        if (!is_valid && hdr->null_count > 0)
            hdr->null_count--;
    }
}

DF_API bool df_slice(df_t *df, size_t offset, size_t count)
{
    if (!df) {
        df__set_error("df_slice: no dataframe");
        return false;
    }

    size_t nrows = df_nrows(df);
    if (offset > nrows) {
        offset = nrows;
        count = 0;
    } else if (count > nrows - offset) {
        count = nrows - offset;
    }

    size_t end = offset + count;

    for (size_t c = 0; c < df->ncols; ++c) {
        char *col = (char *)df->cols[c];
        df_col_hdr *hdr = df__hdr(col);

        df__col_drop_range(col, 0, offset);
        df__col_drop_range(col, end, hdr->len);

        if (offset > 0 && count > 0) {
            memmove(col, col + offset * hdr->elem_size, count * hdr->elem_size);
            if (hdr->valid)
                memmove(hdr->valid, hdr->valid + offset, count);
        }

        hdr->len = count;
    }

    return  true;
}

DF_API bool df_head(df_t *df, size_t n)
{
    return df_slice(df, 0, n);
}

DF_API bool df_tail(df_t *df, size_t n)
{
    if (!df) {
        df__set_error("df_tail: no dataframe");
        return false;
    }

    size_t nrows = df_nrows(df);
    size_t start = nrows > n ? nrows - n : 0;

    return df_slice(df, start, n);
}

DF_API bool df_rename(df_t *df, const char *old_name, const char *new_name)
{
    if (!df || !old_name || !new_name) {
        df__set_error("df_rename: needs a dataframe and column names");
        df__fail(df);
        return false;
    }

    for (size_t c = 0; c < df->ncols; ++c) {
        const char *other = df_col_name(df->cols[c]);
        if (*new_name && strcmp(old_name, new_name) != 0 && other && strcmp(other, new_name) == 0) {
            df__set_error("df_rename: column '%s' already exists", new_name);
            df__fail(df);
            return false;
        }
    }

    for (size_t c = 0; c < df->ncols; ++c) {
        df_col_hdr *hdr = df__hdr(df->cols[c]);
        if (!hdr->name || strcmp(hdr->name, old_name) != 0)
            continue;

        char *copy = df__strdup(new_name);
        if (!copy) {
            df__set_error("df_rename: out of memory");
            df__fail(df);
            return false;
        }

        DF_FREE(hdr->name);
        hdr->name = copy;
        return true;
    }

    df__set_error("df_rename: no column '%s'", old_name);
    df__fail(df);
    return false;
}

static bool df__drop_nulls_cols(df_t *df, void *const *targets, size_t ntargets)
{
    bool any_nulls = false;
    for (size_t t = 0; t < ntargets; t++) {
        if (df_null_count(targets[t]) > 0) {
            any_nulls = true;
            break;
        }
    }
    if (!any_nulls)
        return true;

    size_t *keep = NULL;
    size_t nrows = df_nrows(df);

    for (size_t r = 0; r < nrows; r++) {
        bool row_null = false;
        for (size_t t = 0; t < ntargets; t++) {
            if (df_is_null(targets[t], r)) {
                row_null = true;
                break;
            }
        }
        if (row_null)
            continue;

        if (!df_push(keep, r)) {
            df_col_free(keep);
            df__fail(df);
            return false;
        }
    }

    df__keep_rows(df, keep, df_len(keep));
    df_col_free(keep);
    return true;
}

DF_API bool df_drop_any_null(df_t *df)
{
    if (!df) {
        df__set_error("df_drop_any_null: no dataframe");
        return false;
    }
    return df__drop_nulls_cols(df, df->cols, df->ncols);
}

DF_API bool df__drop_nulls(df_t *df, const char *const *names, size_t nnames)
{
    if (!df || !names || nnames == 0) {
        df__set_error("df_drop_nulls: needs a dataframe and column names");
        df__fail(df);
        return false;
    }

    void **targets = (void **)DF_MALLOC(nnames * sizeof(void *));
    if (!targets) {
        df__set_error("df_drop_nulls: out of memory");
        df__fail(df);
        return false;
    }

    for (size_t i = 0; i < nnames; i++) {
        void *found = NULL;
        for (size_t c = 0; c < df->ncols; c++) {
            const char *cname = df_col_name(df->cols[c]);
            if (names[i] && cname && strcmp(cname, names[i]) == 0) {
                found = df->cols[c];
                break;
            }
        }
        if (!found) {
            df__set_error("df_drop_nulls: no column '%s'", names[i] ? names[i] : "(null)");
            DF_FREE(targets);
            df__fail(df);
            return false;
        }
        targets[i] = found;
    }

    bool ok = df__drop_nulls_cols(df, targets, nnames);
    DF_FREE(targets);
    return ok;
}

#if defined(_MSC_VER)
static __declspec(thread) void       *df__fill_col;
static __declspec(thread) size_t      df__fill_row_idx;
static __declspec(thread) bool        df__fill_has_nulls;
static __declspec(thread) bool        df__fill_ok_empty;
static __declspec(thread) const char *df__fill_str_dummy;
#else
static _Thread_local void       *df__fill_col;
static _Thread_local size_t      df__fill_row_idx;
static _Thread_local bool        df__fill_has_nulls;
static _Thread_local bool        df__fill_ok_empty;
static _Thread_local const char *df__fill_str_dummy;
#endif

static size_t df__first_null(const void *col)
{
    const df_col_hdr *hdr = df__hdr(col);
    if (!hdr->valid)
        return 0;

    for (size_t r = 0; r < hdr->len; r++) {
        if (!hdr->valid[r])
            return r;
    }

    return 0;
}

static bool df__fill_strs(char **col, df_col_hdr *hdr, size_t first)
{
    const char *src = col[first];
    col[first] = NULL;
    if (!src) {
        df__set_error("df_fill_null: cannot fill with NULL");
        return false;
    }

    /* Every filled row shares one copy. */
    char *copy = df__str_new(src);
    if (!copy) {
        df__set_error("out of memory");
        return false;
    }

    for (size_t r = first; r < hdr->len; r++) {
        if (!hdr->valid[r])
            col[r] = df__str_retain(copy);
    }
    df__str_release(copy);

    return true;
}

DF_API bool df__fill_begin(void *col, size_t elem_size, df_type type, const char *val_text)
{
    df__fill_ok_empty = false;
    if (!col) {
        df__set_error("df_fill_null: the column is NULL");
        return false;
    }

    const char *text_end = val_text + strlen(val_text);
    if (df__text_is_null(val_text, text_end)) {
        df__set_error("df_fill_null: DF_NULL is not a fill value");
        DF_ASSERT(!"df_fill_null with DF_NULL");
        return false;
    }
    if (df__refuse_hidden_null(val_text, text_end))
        return false;

    df_col_hdr *hdr = df__hdr(col);
    bool matches = hdr->type == type && hdr->elem_size == elem_size;
    if (!matches)
        df__set_error("df_fill_null: the value type does not match the column type");
    DF_ASSERT(matches && "df_fill_null with the wrong column type");
    if (!matches)
        return false;

    if (hdr->null_count == 0 && !hdr->own_ptrs) {
        df__fill_ok_empty = true;
        return false;
    }

    df__fill_col = col;
    df__fill_has_nulls = hdr->null_count > 0;
    df__fill_row_idx = df__fill_has_nulls ? df__first_null(col) : 0;
    df__fill_str_dummy = NULL;
    return true;
}

DF_API void *df__fill_slot(void)
{
    if (!df__fill_has_nulls)
        return &df__fill_str_dummy;

    return (char *)df__fill_col + df__fill_row_idx * df__hdr(df__fill_col)->elem_size;
}

DF_API size_t df__fill_row(void)
{
    return df__fill_row_idx;
}

DF_API bool df__fill_commit_cur(const char *val_text)
{
    (void)val_text;
    if (!df__fill_has_nulls) {
        const char *s = NULL;
        memcpy(&s, &df__fill_str_dummy, sizeof(s));
        if (!s) {
            df__set_error("df_fill_null: cannot fill with NULL");
            return false;
        }
        return true;
    }

    void *col = df__fill_col;
    df_col_hdr *hdr = df__hdr(col);
    size_t first = df__fill_row_idx;

    if (hdr->own_ptrs) {
        if (!df__fill_strs((char **)col, hdr, first))
            return false;
    } else {
        const char *src = (const char *)col + first * hdr->elem_size;
        for (size_t r = first + 1; r < hdr->len; r++) {
            if (!hdr->valid[r])
                memcpy((char *)col + r * hdr->elem_size, src, hdr->elem_size);
        }
    }

    memset(hdr->valid, 1, hdr->len);
    hdr->null_count = 0;
    return true;
}

DF_API bool df__fill_done(void)
{
    return df__fill_ok_empty;
}

static size_t df__find_col_idx(const df_t *df, const char *name) 
{
    if (!df || !name)
        return SIZE_MAX;
    
    for (size_t c = 0; c < df->ncols; ++c) {
        const char *cname = df_col_name(df->cols[c]);
        if (cname && strcmp(cname, name) == 0) 
            return c;
    }

    return SIZE_MAX;
}

DF_API bool df__select(df_t *df, const char *const *names, size_t nnames)
{
    if (!df || !names || nnames == 0 || df->ncols == 0) {
        df__set_error(!df ? "df_select: no dataframe"
                          : (!names || nnames == 0) ? "df_select: needs column names"
                                                    : "df_select: no columns");
        df__fail(df);
        return false;
    }

    void **next = (void **)DF_MALLOC(nnames * sizeof(void *));
    bool *kept = (bool *)DF_CALLOC(df->ncols, sizeof(bool));
    if (!next || !kept) {
        DF_FREE(next);
        DF_FREE(kept);
        df__set_error("df_select: out of memory");
        df__fail(df);
        return false;
    }

    for (size_t i = 0; i < nnames; ++i) {
        size_t idx = df__find_col_idx(df, names[i]);
        if (idx == SIZE_MAX || kept[idx]) {
            df__set_error(idx == SIZE_MAX ? "df_select: no column '%s'"
                                          : "df_select: column '%s' is listed twice",
                          names[i] ? names[i] : "(null)");
            DF_FREE(next);
            DF_FREE(kept);
            df__fail(df);
            return false;
        }

        kept[idx] = true;
        next[i] = df->cols[idx];
    }

    for (size_t c = 0; c < df->ncols; ++c) {
        if (!kept[c]) df__col_free(df->cols[c]);
    }

    DF_FREE(df->cols);
    DF_FREE(kept);
    df->cols = next;
    df->ncols = nnames;
    df->cols_cap = nnames;
    return true;
}

DF_API bool df__drop(df_t *df, const char *const *names, size_t nnames)
{
    if (!df || !names || nnames == 0 || df->ncols == 0) {
        df__set_error(!df ? "df_drop: no dataframe"
                          : (!names || nnames == 0) ? "df_drop: needs column names"
                                                    : "df_drop: no columns");
        df__fail(df);
        return false;
    }

    bool *drop = (bool *)DF_CALLOC(df->ncols, sizeof(bool));
    if (!drop) {
        df__set_error("df_drop: out of memory");
        df__fail(df);
        return false;
    }

    for (size_t i = 0; i < nnames; ++i) {
        size_t idx = df__find_col_idx(df, names[i]);
        if (idx == SIZE_MAX) {
            df__set_error("df_drop: no column '%s'", names[i] ? names[i] : "(null)");
            DF_FREE(drop);
            df__fail(df);
            return false;
        }

        drop[idx] = true;
    }

    size_t k = 0;
    for (size_t c = 0; c < df->ncols; ++c) {
        if (drop[c]) 
            df__col_free(df->cols[c]);
        else 
            df->cols[k++] = df->cols[c];
    }

    df->ncols = k;
    DF_FREE(drop);

    return true;
}

static void *df__col_clone(const void *src) 
{
    const df_col_hdr *sh = df__hdr(src);
    void *dst = df__col_grow(NULL, sh->len, sh->elem_size);
    if (!dst) return NULL;

    df_col_hdr *dh = df__hdr(dst);
    *dh = (df_col_hdr){
        .cap       = dh->cap,
        .elem_size = sh->elem_size,
        .type      = sh->type,
        .own_ptrs  = sh->own_ptrs,
        .is_flt    = sh->is_flt,
        .is_uns    = sh->is_uns,
        .time_kind = sh->time_kind,
    };

    if (sh->own_ptrs) {
        for (size_t r = 0; r < sh->len; r++) {
            char *s = df_is_null(src, r) ? NULL : ((char *const *)src)[r];
            void *next = s ? df__col_push_owned((char **)dst, df__str_retain(s))
                           : df__col_push_str((char **)dst, NULL);
            if (!next) { 
                df__col_free(dst); 
                return NULL; 
            }

            dst = next;
        }

        return dst;
    }

    if (sh->valid) {
        dh->valid = (uint8_t *)DF_MALLOC(dh->cap);
        if (!dh->valid) {
            df__set_error("out of memory");
            df__col_free(dst);
            return NULL;
        }

        memset(dh->valid, 1, dh->cap);
        if (sh->len) 
            memcpy(dh->valid, sh->valid, sh->len);

        dh->valid_cap  = dh->cap;
        dh->null_count = sh->null_count;
    }

    if (sh->len) 
        memcpy(dst, src, sh->len * sh->elem_size);

    dh->len = sh->len;

    return dst;
}

DF_API df_t *df_clone(const df_t *df)
{
    if (!df) {
        df__set_error("df_clone: no dataframe");
        return NULL;
    }
    df_t *copy = df_new();
    if (!copy) return NULL;   /* df_new set the error */

    for (size_t c = 0; c < df->ncols; ++c) {
        void *col = df__col_clone(df->cols[c]);
        df_col_hdr *sh = df__hdr(df->cols[c]);

        if (!col || !df__add_col(copy, sh->name, col, sh->elem_size, sh->type)) {
            df__col_free(col);
            df_free(copy);
            return NULL;
        }
    }

    return copy;
}

static int df__cmp_elem(const void *col, size_t a, size_t b, df_order order)
{
    bool na = df_is_null(col, a);
    bool nb = df_is_null(col, b);
    if (na || nb)
        return na == nb ? 0 : (na ? 1 : -1);   /* NULLs always last */

    const df_col_hdr *h = df__hdr(col);
    const char *pa = (const char *)col + a * h->elem_size;
    const char *pb = (const char *)col + b * h->elem_size;
    int r = 0;

    if (h->own_ptrs) {
        const char *sa = *(const char *const *)pa;
        const char *sb = *(const char *const *)pb;
        r = strcmp(sa ? sa : "", sb ? sb : "");
    } else if (h->type == DF_T_OTHER) {
        r = memcmp(pa, pb, h->elem_size);   /* a struct is not a number */
    } else if (h->is_flt) {
        double va = df__load_f64(pa, h->elem_size);
        double vb = df__load_f64(pb, h->elem_size);
        bool nana = va != va, nanb = vb != vb;
        if (nana || nanb)
            return nana == nanb ? 0 : (nana ? 1 : -1);
        r = (va > vb) - (va < vb);
    } else if (h->is_uns && df__is_int_size(h->elem_size)) {
        uint64_t va = df__load_u64(pa, h->elem_size);
        uint64_t vb = df__load_u64(pb, h->elem_size);
        r = (va > vb) - (va < vb);
    } else if (df__is_int_size(h->elem_size)) {
        int64_t va = df__load_i64(pa, h->elem_size);
        int64_t vb = df__load_i64(pb, h->elem_size);
        r = (va > vb) - (va < vb);
    } else {
        r = memcmp(pa, pb, h->elem_size);
    }

    return order == DF_DESC ? -r : r;
}

static void df__merge_runs(const size_t *src, size_t *dst,
                           size_t lo, size_t mid, size_t hi,
                           const void *col, df_order order)
{
    size_t i = lo, j = mid, k = lo;
    while (i < mid && j < hi) {
        if (df__cmp_elem(col, src[i], src[j], order) <= 0)
            dst[k++] = src[i++];
        else
            dst[k++] = src[j++];
    }
    while (i < mid) dst[k++] = src[i++];
    while (j < hi)  dst[k++] = src[j++];
}

/* Sort the row numbers in idx by one column, keeping the order of equal rows. */
static void df__mergesort_idx(const void *col, size_t nrows, df_order order,
                              size_t *idx, size_t *tmp)
{
    size_t *src = idx, *dst = tmp;
    for (size_t w = 1; w < nrows; w *= 2) {
        for (size_t lo = 0; lo < nrows; lo += 2 * w) {
            size_t mid = lo + w < nrows ? lo + w : nrows;
            size_t hi  = lo + 2 * w < nrows ? lo + 2 * w : nrows;
            df__merge_runs(src, dst, lo, mid, hi, col, order);
        }
        size_t *swap = src; src = dst; dst = swap;
    }

    if (src != idx)
        memcpy(idx, src, nrows * sizeof(size_t));
}

/* A 64-bit key with the same order as the value. */
static uint64_t df__radix_key(const df_col_hdr *h, const char *p)
{
    if (h->is_flt) {
        double v = df__load_f64(p, h->elem_size);
        if (v == 0.0)
            v = 0.0;                          /* -0.0 equals 0.0 */
        uint64_t u;
        memcpy(&u, &v, sizeof(u));
        return (u >> 63) ? ~u : u | (1ULL << 63);
    }
    if (h->is_uns)
        return df__load_u64(p, h->elem_size);

    return (uint64_t)df__load_i64(p, h->elem_size) ^ (1ULL << 63);
}

enum {
    DF__RADIX_PASSES  = 8,
    DF__RADIX_BUCKETS = 256,
};

static void df__radix_place_special(const void *col, const size_t *idx, size_t nrows,
                                    size_t *tmp, size_t at_nan, size_t at_nul)
{
    const df_col_hdr *h = df__hdr(col);
    for (size_t i = 0; i < nrows; i++) {
        size_t r = idx[i];
        if (df_is_null(col, r)) {
            tmp[at_nul++] = r;
            continue;
        }
        if (!h->is_flt)
            continue;
        double v = df__load_f64((const char *)col + r * h->elem_size, h->elem_size);
        if (v != v)
            tmp[at_nan++] = r;
    }
}

/* A stable radix sort of idx by a number column. keys is scratch space for one
 * uint64_t per row. NaN rows go after the numbers and null rows go last, both
 * in their current order. */
static void df__radix_idx(const void *col, size_t nrows, df_order order,
                          size_t *idx, size_t *tmp, uint64_t *keys)
{
    const df_col_hdr *h = df__hdr(col);
    size_t count[DF__RADIX_PASSES][DF__RADIX_BUCKETS];
    memset(count, 0, sizeof(count));

    /* Numbers first, in their current order. NaN and null rows are set aside. */
    size_t m = 0, nan = 0, nul = 0;
    for (size_t i = 0; i < nrows; i++) {
        size_t r = idx[i];
        if (df_is_null(col, r)) {
            nul++;
            continue;
        }
        const char *p = (const char *)col + r * h->elem_size;
        if (h->is_flt && df__load_f64(p, h->elem_size) != df__load_f64(p, h->elem_size)) {
            nan++;
            continue;
        }
        uint64_t k = df__radix_key(h, p);
        if (order == DF_DESC)
            k = ~k;
        keys[r] = k;
        for (int d = 0; d < DF__RADIX_PASSES; d++)
            count[d][(k >> (8 * d)) & 255]++;
        tmp[m++] = r;
    }

    if (nan || nul)
        df__radix_place_special(col, idx, nrows, tmp, m, m + nan);
    memcpy(idx, tmp, nrows * sizeof(size_t));

    size_t *src = idx, *dst = tmp;
    for (int d = 0; m > 1 && d < DF__RADIX_PASSES; d++) {
        if (count[d][(keys[src[0]] >> (8 * d)) & 255] == m)
            continue;                         /* every row has the same digit */

        size_t at = 0;
        for (int b = 0; b < DF__RADIX_BUCKETS; b++) {
            size_t n = count[d][b];
            count[d][b] = at;
            at += n;
        }
        for (size_t i = 0; i < m; i++)
            dst[count[d][(keys[src[i]] >> (8 * d)) & 255]++] = src[i];

        size_t *swap = src; src = dst; dst = swap;
    }

    if (src != idx)
        memcpy(idx, src, m * sizeof(size_t));
}

static void df__apply_perm(void *col, const size_t *perm, size_t nrows,
                           char *buf, uint8_t *vbuf)
{
    if (!col || !perm || !buf || nrows == 0)
        return;

    df_col_hdr *hdr = df__hdr(col);
    size_t esz = hdr->elem_size;

    /* Fixed sizes let the compiler move a value without a memcpy call. */
    if (esz == 8) {
        const uint64_t *in = (const uint64_t *)col;
        uint64_t *out = (uint64_t *)(void *)buf;
        for (size_t i = 0; i < nrows; i++)
            out[i] = in[perm[i]];
    } else {
        for (size_t i = 0; i < nrows; i++)
            memcpy(buf + i * esz, (const char *)col + perm[i] * esz, esz);
    }
    memcpy(col, buf, nrows * esz);

    if (hdr->valid && vbuf) {
        for (size_t i = 0; i < nrows; i++)
            vbuf[i] = hdr->valid[perm[i]];
        memcpy(hdr->valid, vbuf, nrows);
    }
}

/* A parallel merge sort: sort equal slices of idx, then merge neighbours until
 * one run is left. Runs stay in row order and a merge takes the left one on a
 * tie, so the sort is stable, as the serial one is. */
typedef struct {
    const void *col;
    df_order    order;
    size_t     *src, *dst;
    size_t      n;
    size_t      width;      /* the length of a sorted run */
} df__msort;

static void df__msort_slice(void *ctx, size_t task, size_t worker)
{
    df__msort *m = (df__msort *)ctx;
    (void)worker;
    size_t lo = task * m->width;
    size_t len = m->n - lo < m->width ? m->n - lo : m->width;
    df__mergesort_idx(m->col, len, m->order, m->src + lo, m->dst + lo);
}

static void df__msort_merge(void *ctx, size_t task, size_t worker)
{
    df__msort *m = (df__msort *)ctx;
    (void)worker;
    size_t lo = task * 2 * m->width;
    size_t mid = lo + m->width < m->n ? lo + m->width : m->n;
    size_t hi  = lo + 2 * m->width < m->n ? lo + 2 * m->width : m->n;
    df__merge_runs(m->src, m->dst, lo, mid, hi, m->col, m->order);
}

static void df__mergesort_parallel(const void *col, size_t nrows, df_order order,
                                   size_t *idx, size_t *tmp, size_t workers)
{
    df__msort m = { col, order, idx, tmp, nrows, (nrows + workers - 1) / workers };

    df__parallel((nrows + m.width - 1) / m.width, workers, df__msort_slice, &m);

    for (; m.width < nrows; m.width *= 2) {
        df__parallel((nrows + 2 * m.width - 1) / (2 * m.width), workers, df__msort_merge, &m);
        size_t *swap = m.src; m.src = m.dst; m.dst = swap;
    }

    if (m.src != idx)
        memcpy(idx, m.src, nrows * sizeof(size_t));
}

/* Sort by one or more columns. All memory is taken before any row moves, so a
 * failure leaves the rows as they were. */
static bool df__sort_rows(df_t *df, const df_sort_key *keys, size_t nkeys)
{
    size_t nrows = df_nrows(df);
    if (nrows <= 1)
        return true;

    size_t max_esz = sizeof(uint64_t);   /* buf also holds the radix keys */
    bool any_valid = false;
    for (size_t c = 0; c < df->ncols; c++) {
        df_col_hdr *h = df__hdr(df->cols[c]);
        if (h->elem_size > max_esz) max_esz = h->elem_size;
        if (h->valid) any_valid = true;
    }

    size_t  *perm = (size_t *)DF_MALLOC(nrows * sizeof(size_t));
    size_t  *tmp  = (size_t *)DF_MALLOC(nrows * sizeof(size_t));
    char    *buf  = (char *)DF_MALLOC(nrows * max_esz);
    uint8_t *vbuf = any_valid ? (uint8_t *)DF_MALLOC(nrows) : NULL;

    if (!perm || !tmp || !buf || (any_valid && !vbuf)) {
        DF_FREE(perm); DF_FREE(tmp); DF_FREE(buf); DF_FREE(vbuf);
        df__set_error("df_sort: out of memory");
        df__fail(df);
        return false;
    }

    for (size_t i = 0; i < nrows; i++)
        perm[i] = i;

    size_t threads = nrows < DF_PARALLEL_MIN_ROWS ? 1 : (size_t)df_threads();

    /* Each sort is stable, so sort by the least important key first. */
    for (size_t k = nkeys; k-- > 0;) {
        const void *col = df->cols[df__find_col_idx(df, keys[k].col)];
        const df_col_hdr *h = df__hdr(col);
        bool number = !h->own_ptrs && h->type != DF_T_OTHER && df__is_int_size(h->elem_size);

        if (number)
            df__radix_idx(col, nrows, keys[k].order, perm, tmp, (uint64_t *)(void *)buf);
        else if (threads > 1)
            df__mergesort_parallel(col, nrows, keys[k].order, perm, tmp, threads);
        else
            df__mergesort_idx(col, nrows, keys[k].order, perm, tmp);
    }

    for (size_t c = 0; c < df->ncols; c++)
        df__apply_perm(df->cols[c], perm, nrows, buf, vbuf);

    DF_FREE(perm);
    DF_FREE(tmp);
    DF_FREE(buf);
    DF_FREE(vbuf);
    return true;
}

DF_API bool df_sort(df_t *df, const char *col_name, df_order order)
{
    if (!df) {
        df__set_error("df_sort: no dataframe");
        return false;
    }
    if (df__find_col_idx(df, col_name) == SIZE_MAX) {
        df__set_error("df_sort: no column '%s'", col_name ? col_name : "(null)");
        df__fail(df);
        return false;
    }

    df_sort_key key = { col_name, order };
    return df__sort_rows(df, &key, 1);
}

DF_API bool df__sort_by(df_t *df, const df_sort_key *keys, size_t nkeys)
{
    if (!df || !keys || nkeys == 0) {
        df__set_error("df_sort_by: needs a dataframe and a key");
        df__fail(df);
        return false;
    }
    /* Check every key first, so a bad name leaves the rows as they are. */
    for (size_t k = 0; k < nkeys; k++) {
        if (df__find_col_idx(df, keys[k].col) == SIZE_MAX) {
            df__set_error("df_sort_by: no column '%s'", keys[k].col ? keys[k].col : "(null)");
            df__fail(df);
            return false;
        }
    }

    return df__sort_rows(df, keys, nkeys);
}

static bool df__str_check(const void *col)
{
    if (col && df__hdr(col)->own_ptrs)
        return true;

    df__set_error("this function needs a string column");
    return false;
}

static bool df__is_ascii_space(unsigned char c)
{
    return c == ' ' || (c >= '\t' && c <= '\r');
}

/* Strings can be shared, so write the result to a new string. Equal results share one. */
static bool df__str_apply(void *col, bool trim, int (*fn)(int))
{
    if (!df__str_check(col))
        return false;

    char **s = (char **)col;
    df__pool pool = {0};
    char *buf = NULL;
    size_t cap = 0;
    bool ok = true;

    for (size_t r = 0; ok && r < df_len(col); r++) {
        if (df_is_null(col, r))
            continue;

        const char *a = s[r], *b = a + strlen(a);
        while (trim && df__is_ascii_space((unsigned char)*a)) a++;
        while (trim && b > a && df__is_ascii_space((unsigned char)b[-1])) b--;
        size_t n = (size_t)(b - a);

        if (n + 1 > cap) {
            char *grown = (char *)DF_REALLOC(buf, n + 1);
            if (!grown) {
                ok = false;
                break;
            }
            buf = grown;
            cap = n + 1;
        }
        for (size_t i = 0; i < n; i++) {
            unsigned char c = (unsigned char)a[i];
            buf[i] = (fn && c < 128) ? (char)fn(c) : (char)c;
        }
        buf[n] = '\0';

        /* Unchanged strings go through the pool too, so equal results stay shared. */
        char *next = df__pool_get(&pool, buf);
        if (!next) {
            ok = false;
            break;
        }
        df__str_release(s[r]);
        s[r] = next;
    }

    df__pool_free(&pool);
    DF_FREE(buf);
    if (!ok)
        df__set_error("out of memory: some rows are unchanged");

    return ok;
}

DF_API bool df_str_trim(void *col)  { return df__str_apply(col, true, NULL); }
DF_API bool df_str_lower(void *col) { return df__str_apply(col, false, tolower); }
DF_API bool df_str_upper(void *col) { return df__str_apply(col, false, toupper); }

/* ---------- the n smallest or largest rows ---------- */

/* Which of two rows comes first after a sort: ties keep the row order. */
static bool df__before(const void *col, size_t a, size_t b, df_order order)
{
    int c = df__cmp_elem(col, a, b, order);
    return c ? c < 0 : a < b;
}

/* heap[0] is the row that comes last among those kept. */
static void df__heap_down(const void *col, size_t *heap, size_t n, size_t i, df_order order)
{
    for (;;) {
        size_t worst = i, l = 2 * i + 1, r = l + 1;
        if (l < n && df__before(col, heap[worst], heap[l], order)) worst = l;
        if (r < n && df__before(col, heap[worst], heap[r], order)) worst = r;
        if (worst == i)
            return;

        size_t swap = heap[i]; heap[i] = heap[worst]; heap[worst] = swap;
        i = worst;
    }
}

static void df__top_select_rows(const void *col, size_t nrows, size_t n,
                                df_order order, size_t *heap, uint8_t *keep_flag)
{
    for (size_t i = 0; i < n; i++)
        heap[i] = i;
    for (size_t i = n / 2; i-- > 0;)
        df__heap_down(col, heap, n, i, order);

    for (size_t r = n; r < nrows; r++) {
        if (df__before(col, r, heap[0], order)) {
            heap[0] = r;
            df__heap_down(col, heap, n, 0, order);
        }
    }

    if (keep_flag) {
        for (size_t i = 0; i < n; i++)
            keep_flag[heap[i]] = 1;
    }

    /* Heapsort the max-heap in place; df__before breaks ties by row index. */
    for (size_t end = n; end-- > 1;) {
        size_t swap = heap[0];
        heap[0] = heap[end];
        heap[end] = swap;
        df__heap_down(col, heap, end, 0, order);
    }
}

static void df__top_apply_col(void *dst, const size_t *heap, size_t n, size_t nrows,
                              const uint8_t *keep_flag, char *buf, uint8_t *vbuf)
{
    df_col_hdr *h = df__hdr(dst);

    if (h->own_ptrs) {
        char **s = (char **)dst;
        for (size_t r = 0; r < nrows; r++) {
            if (!keep_flag[r] && (!h->valid || h->valid[r]))
                df__str_release(s[r]);
        }
    }

    df__apply_perm(dst, heap, n, buf, vbuf);
    h->len = n;
    if (!h->valid)
        return;

    size_t nulls = 0;
    for (size_t i = 0; i < n; i++)
        nulls += !h->valid[i];
    h->null_count = nulls;
}

DF_API bool df_top(df_t *df, const char *col_name, size_t n, df_order order)
{
    if (!df) {
        df__set_error("df_top: no dataframe");
        return false;
    }
    size_t col_idx = df__find_col_idx(df, col_name);
    if (col_idx == SIZE_MAX) {
        df__set_error("df_top: no column '%s'", col_name ? col_name : "(null)");
        df__fail(df);
        return false;
    }

    size_t nrows = df_nrows(df);
    if (n >= nrows)
        return df_sort(df, col_name, order);
    if (n == 0)
        return df_head(df, 0);

    size_t max_esz = 1;
    bool any_valid = false, any_ptrs = false;
    for (size_t c = 0; c < df->ncols; c++) {
        const df_col_hdr *h = df__hdr(df->cols[c]);
        if (h->elem_size > max_esz) max_esz = h->elem_size;
        if (h->valid) any_valid = true;
        if (h->own_ptrs) any_ptrs = true;
    }

    /* Take every scratch buffer before mutating df, so OOM leaves df untouched. */
    size_t  *heap      = (size_t *)DF_MALLOC(n * sizeof(size_t));
    uint8_t *keep_flag = any_ptrs ? (uint8_t *)DF_CALLOC(nrows, 1) : NULL;
    char    *buf       = (char *)DF_MALLOC(n * max_esz);
    uint8_t *vbuf      = any_valid ? (uint8_t *)DF_MALLOC(n) : NULL;
    if (!heap || (any_ptrs && !keep_flag) || !buf || (any_valid && !vbuf)) {
        DF_FREE(heap); DF_FREE(keep_flag); DF_FREE(buf); DF_FREE(vbuf);
        df__set_error("df_top: out of memory");
        df__fail(df);
        return false;
    }

    df__top_select_rows(df->cols[col_idx], nrows, n, order, heap, keep_flag);
    for (size_t c = 0; c < df->ncols; c++)
        df__top_apply_col(df->cols[c], heap, n, nrows, keep_flag, buf, vbuf);

    DF_FREE(heap); DF_FREE(keep_flag); DF_FREE(buf); DF_FREE(vbuf);
    return true;
}

/* ---------- rows of one dataframe below another ---------- */

static void *df__col_clone(const void *src);

static bool df__append_into_empty(df_t *df, const df_t *more)
{
    for (size_t c = 0; c < more->ncols; c++) {
        const df_col_hdr *h = df__hdr(more->cols[c]);
        void *copy = df__col_clone(more->cols[c]);
        if (copy)
            df__hdr(copy)->time_kind = h->time_kind;
        if (copy && df__add_col(df, h->name ? h->name : "", copy, h->elem_size, h->type))
            continue;

        df__col_free(copy);
        while (df->ncols)
            df__col_free(df->cols[--df->ncols]);
        df__fail(df);
        return false;
    }
    return true;
}

static size_t df__append_find_match(const df_t *more, const char *name, const bool *used)
{
    for (size_t j = 0; j < more->ncols; j++) {
        if (used[j])
            continue;
        const char *mname = df_col_name(more->cols[j]);
        if (name && mname && strcmp(name, mname) == 0)
            return j;
    }
    return SIZE_MAX;
}

static bool df__append_match_cols(const df_t *df, const df_t *more, size_t *from, bool *used)
{
    for (size_t c = 0; c < df->ncols; c++) {
        const df_col_hdr *h = df__hdr(df->cols[c]);
        size_t match = df__append_find_match(more, h->name, used);
        if (match == SIZE_MAX) {
            df__set_error("df_append: the new rows have no column '%s'", h->name ? h->name : "");
            return false;
        }
        used[match] = true;
        from[c] = match;

        const df_col_hdr *m = df__hdr(more->cols[match]);
        if (h->type != m->type || h->elem_size != m->elem_size || h->time_kind != m->time_kind
            || h->is_flt != m->is_flt || h->is_uns != m->is_uns || h->own_ptrs != m->own_ptrs) {
            df__set_error("df_append: column '%s' has a different type", h->name ? h->name : "");
            return false;
        }
    }
    return true;
}

static bool df__append_reserve(df_t *df, const df_t *more, const size_t *from, size_t total)
{
    for (size_t c = 0; c < df->ncols; c++) {
        const void *src = more->cols[from[c]];
        df_col_hdr *h = df__hdr(df->cols[c]);
        if (h->cap < total) {
            void *grown = df__col_grow(df->cols[c], total, h->elem_size);
            if (!grown)
                return false;
            df->cols[c] = grown;
            h = df__hdr(grown);
        }
        if (h->valid || df__hdr(src)->null_count == 0)
            continue;

        h->valid = (uint8_t *)DF_MALLOC(h->cap);
        if (!h->valid) {
            df__set_error("df_append: out of memory");
            return false;
        }
        memset(h->valid, 1, h->cap);
        h->valid_cap = h->cap;
    }
    return true;
}

static void df__append_copy(df_t *df, const df_t *more, const size_t *from,
                            size_t have, size_t add)
{
    for (size_t c = 0; c < df->ncols; c++) {
        const void *src = more->cols[from[c]];
        df_col_hdr *h = df__hdr(df->cols[c]);
        char *to = (char *)df->cols[c] + have * h->elem_size;

        if (h->own_ptrs) {
            char **out = (char **)(void *)to;
            for (size_t r = 0; r < add; r++)
                out[r] = df_is_null(src, r) ? NULL : df__str_retain(((char *const *)src)[r]);
        } else if (add) {
            memcpy(to, src, add * h->elem_size);
        }
        if (h->valid) {
            for (size_t r = 0; r < add; r++)
                h->valid[have + r] = !df_is_null(src, r);
        }
        h->null_count += df__hdr(src)->null_count;
        h->len = have + add;
    }
}

DF_API bool df_append(df_t *df, const df_t *more)
{
    if (!df || !more || df == more) {
        df__set_error(df && df == more ? "df_append: cannot add a dataframe to itself"
                                       : "df_append: needs two dataframes");
        df__fail(df);
        return false;
    }
    if (df->ncols == 0)
        return df__append_into_empty(df, more);

    size_t have = df_nrows(df), add = df_nrows(more);
    if (df->ncols != more->ncols) {
        df__set_error("df_append: the dataframes have %zu and %zu columns",
                      df->ncols, more->ncols);
        df__fail(df);
        return false;
    }
    if (add > SIZE_MAX - have) {
        df__set_error("df_append: too many rows");
        df__fail(df);
        return false;
    }

    size_t *from = (size_t *)DF_MALLOC(df->ncols * sizeof(size_t));
    bool *used = (bool *)DF_CALLOC(more->ncols, sizeof(bool));
    if (!from || !used) {
        DF_FREE(from); DF_FREE(used);
        df__set_error("df_append: out of memory");
        df__fail(df);
        return false;
    }

    bool ok = df__append_match_cols(df, more, from, used)
           && df__append_reserve(df, more, from, have + add);
    if (ok)
        df__append_copy(df, more, from, have, add);

    DF_FREE(from);
    DF_FREE(used);
    if (!ok)
        df__fail(df);
    return ok;
}

