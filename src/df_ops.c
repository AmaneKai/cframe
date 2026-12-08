#include "df_api.h"
#include "df_internal.h"
#include <stddef.h>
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


