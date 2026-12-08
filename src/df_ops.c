#include "df_api.h"
#include "df_internal.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

static void df__col_drop_range(void *col, size_t from, size_t to) 
{
    df_col_hdr *hdr = df__hdr(col);
    for (size_t r = from; r < to; ++r) {
        bool is_valid = !hdr->valid || hdr->valid[r];

        if (hdr->own_ptrs && is_valid)
            DF_FREE(((void **)col)[r]);
        if (!is_valid)
            hdr->null_count--;
    }
}

DF_API bool df_slice(df_t *df, size_t offset, size_t count)
{
    if (!df) return false;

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
    if (!df) return false;

    size_t nrows = df_nrows(df);
    size_t start = nrows > n ? nrows - n : 0;

    return df_slice(df, start, n);
}

DF_API bool df_rename(df_t *df, const char *old_name, const char *new_name)
{
    if (!df || !old_name || !new_name) {
        df__fail(df);
        return false;
    }

    for (size_t c = 0; c < df->ncols; ++c) {
        df_col_hdr *hdr = df__hdr(df->cols[c]);
        if (!hdr->name || strcmp(hdr->name, old_name) != 0)
            continue;

        char *copy = df__strdup(new_name);
        if (!copy) {
            df__fail(df);
            return false;
        }

        DF_FREE(hdr->name);
        hdr->name = copy;
        return true;
    }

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
    if (!df)
        return false;
    return df__drop_nulls_cols(df, df->cols, df->ncols);
}

DF_API bool df__drop_nulls(df_t *df, const char *const *names, size_t nnames)
{
    if (!df || !names || nnames == 0) {
        df__fail(df);
        return false;
    }

    void **targets = (void **)DF_MALLOC(nnames * sizeof(void *));
    if (!targets) {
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

DF_API bool df__fill_ready(void *col, size_t elem_size, df_type type)
{
    if (!col) return false;

    df_col_hdr *hdr = df__hdr(col);
    if (hdr->type != type || hdr->elem_size != elem_size)
        return false;

    return hdr->null_count > 0;
}

DF_API bool df__fill_empty_ok(void *col, size_t elem_size, df_type type)
{
    if (!col) return false;

    df_col_hdr *hdr = df__hdr(col);
    bool matches = hdr->type == type && hdr->elem_size == elem_size;
    DF_ASSERT(matches && "df_fill_null with the wrong column type");

    return matches;
}

DF_API size_t df__first_null(const void *col)
{
    const df_col_hdr *hdr = df__hdr(col);

    for (size_t r = 0; r < hdr->len; r++) {
        if (!hdr->valid[r])
            return r;
    }

    return 0;
}

static void df__fill_str_rollback(char **col, const uint8_t *valid, size_t from, size_t to) 
{
    for (size_t j = from; j < to; j++) {
        if (valid[j]) continue;
        DF_FREE(col[j]);
        col[j] = NULL;
    }
}

static bool df__fill_strs(char **col, df_col_hdr *hdr, size_t first) 
{
    const char *src = col[first];
    col[first] = NULL;
    if (!src) return false;

    for (size_t r = first; r < hdr->len; r++) {
        if (hdr->valid[r])
            continue;

        char *copy = df__strdup(src);
        if (!copy) {
            df__fill_str_rollback(col, hdr->valid, first, r);
            return false;
        }
        col[r] = copy;
    }

    return true;

}

DF_API bool df__fill_commit(void *col)
{
    df_col_hdr *hdr = df__hdr(col);
    size_t first = df__first_null(col);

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
    if (!df || !names || nnames == 0 || df->cols == 0) {
        df__fail(df);
        return false;
    }

    void **next = (void **)DF_MALLOC(nnames * sizeof(void *));
    bool *kept = (bool *)DF_CALLOC(df->ncols, sizeof(bool));
    if (!next || !kept) {
        DF_FREE(next);
        DF_FREE(kept);
        df__fail(df);
        return false;
    }

    for (size_t i = 0; i < nnames; ++i) {
        size_t idx = df__find_col_idx(df, names[i]);
        if (idx == SIZE_MAX || kept[idx]) {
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
    if (!df || !names || nnames == 0 || df->cols == 0) {
        df__fail(df);
        return false;
    }

    bool *drop = (bool *)DF_CALLOC(df->ncols, sizeof(bool));
    if (!drop) {
        df__fail(df);
        return false;
    }

    for (size_t i = 0; i < nnames; ++i) {
        size_t idx = df__find_col_idx(df, names[i]);
        if (idx == SIZE_MAX) {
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
    };

    if (sh->own_ptrs) {
        for (size_t r = 0; r < sh->len; r++) {
            const char *s = df_is_null(src, r) ? NULL : ((const char *const *)src)[r];
            void *next = df__col_push_str((char **)dst, s);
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
    if (!df) return NULL;
    df_t *copy = df_new();
    if (!copy) return NULL;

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





