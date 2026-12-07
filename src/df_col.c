#include "df_api.h"
#include "df_internal.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

DF__PRIV bool df__grow_valid(df_col_hdr *hdr, size_t new_cap)
{
    if (!hdr || !hdr->valid || hdr->valid_cap >= new_cap)
        return true;

    uint8_t *v = (uint8_t *)DF_REALLOC(hdr->valid, new_cap);
    if (!v) return false;

    hdr->valid = v;
    hdr->valid_cap = new_cap;

    return true;
}

static size_t df__col_bytes(size_t cap, size_t elem_size)
{
    size_t hdr_sz = offsetof(df_col_hdr, data);
    if (elem_size == 0 || cap > (SIZE_MAX - hdr_sz) / elem_size)
        return 0;

    return hdr_sz + cap * elem_size;
}

DF_API void  *df__col_grow(void *col, size_t needed, size_t elem_size)
{

    df_col_hdr *hdr = col ? df__hdr(col) : NULL;
    size_t cap = hdr ? hdr->cap : 0;

    if (!hdr || cap < needed) {
        size_t new_cap = cap ? cap * 2 : 16;
        if (new_cap < needed)
            new_cap = needed;

        size_t total = df__col_bytes(new_cap, elem_size);
        if (!total)
            return NULL;

        if (!df__grow_valid(hdr, new_cap))
            return NULL;

        df_col_hdr *new_hdr = (df_col_hdr *)DF_REALLOC(hdr, total);
        if (!new_hdr)
            return NULL;

        if (!hdr) {
            memset(new_hdr, 0, offsetof(df_col_hdr, data));
            new_hdr->elem_size = elem_size;
        }

        new_hdr->cap = new_cap;
        hdr = new_hdr;
    }

    if (hdr->valid && needed > hdr->len)
        memset(hdr->valid + hdr->len, 1, needed - hdr->len);

    return hdr->data;
}

DF_API void  *df__col_push_null(void *col, size_t elem_size)
{
    size_t len = df_len(col);
    col = df__col_grow(col, len + 1, elem_size);
    if (!col) return NULL;

    df_col_hdr *hdr = df__hdr(col);

    if (!hdr->valid) {
        hdr->valid = (uint8_t *)DF_MALLOC(hdr->cap);
        if (!hdr->valid) return col;
        if (len > 0) memset(hdr->valid, 1, len);
        hdr->valid_cap = hdr->cap;
    }

    memset((char *)col + len * elem_size, 0, elem_size);
    hdr->valid[len] = 0;
    hdr->null_count++;
    hdr->len++;

    return col;
}



DF_API char **df__col_push_str(char **col, const char *s)
{
    if (!s) 
        return (char **)df__col_push_null(*col, sizeof(char *));

    char *copy = df__strdup(s);
    if (!copy) return NULL;

    char **grown = (char **)df__col_grow(col, df_len(col) + 1, sizeof(char *));
    if (!grown) {
        DF_FREE(copy);
        return NULL;
    }

    df_col_hdr *hdr = df__hdr(grown);
    hdr->own_ptrs = true;
    grown[hdr->len++] = copy;

    return grown;
}


DF_API void df__col_free(void *col)
{
    if (!col) return;
    df_col_hdr *hdr = df__hdr(col);

    if (hdr->own_ptrs) {
        for (size_t i = 0; i < hdr->len; ++i) {
            if (!hdr->valid || hdr->valid[i])
                DF_FREE(((void **)col)[i]);
        }
    }

    DF_FREE(hdr->name);
    DF_FREE(hdr->valid);
    DF_FREE(hdr);
}

DF_API df_t *df_new(void) 
{
    return (df_t *)DF_CALLOC(1, sizeof(df_t));
}

DF_API bool df__add_col(df_t *df, const char *name, void *col, size_t elem_size)
{
    if (!df || !name) 
        return false;

    if (!col) {
        col = df__col_grow(NULL, 0,  elem_size);
        if (!col) 
            return false;
    }

    char *name_copy = df__strdup(name);
    if (!name_copy) 
        return false;

    if (df->ncols >= df->cols_cap) {
        size_t new_cap = df->cols_cap ? df->cols_cap * 2 : 8;
        void **p = (void**)DF_REALLOC(df->cols, new_cap * sizeof(void *));

        if (!p) {
            DF_FREE(name_copy);
            return false;
        }

        df->cols = p;
        df->cols_cap = new_cap;
    }

    df_col_hdr *hdr = df__hdr(col);
    DF_FREE(hdr->name);
    hdr->name = name_copy;
    df->cols[df->ncols++] = col;

    return true;
}

DF_API void *df_col(const df_t *df, const char *name)
{
    if (!df || !name) 
        return NULL;

    for (size_t i = 0; i < df->ncols; i++) {
        df_col_hdr *hdr = df__hdr(df->cols[i]);
        if (hdr->name && strcmp(hdr->name, name) == 0)
            return df->cols[i];
    }

    return NULL;
}

DF_API void *df_col_at(const df_t *df, size_t idx)
{
    if (!df || idx >= df->ncols) 
        return NULL;

    return df->cols[idx];
}

DF_API size_t df_nrows(const df_t *df)
{
    return (df && df->ncols > 0) ? df_len(df->cols[0]) : 0;
}

DF_API void df_free(df_t *df)
{
    if (!df) 
        return;

    for (size_t i = 0; i < df->ncols; i++)
        df__col_free(df->cols[i]);

    DF_FREE(df->cols);
    DF_FREE(df);
}

DF_API void df__keep_rows(df_t *df, const size_t *keep, size_t n_keep)
{
    if (!df) 
        return;

    for (size_t c = 0; c < df->ncols; c++) {
        char *col = (char *)df->cols[c];
        df_col_hdr *hdr = df__hdr(col);
        size_t esz = hdr->elem_size;
        size_t k = 0;

        for (size_t row = 0; row < hdr->len; row++) {
            if (k < n_keep && keep[k] == row) {
                if (k != row) 
                    memcpy(col + k * esz, col + row * esz, esz);
                if (hdr->valid) 
                    hdr->valid[k] = hdr->valid[row];

                k++;
                continue;
            }

            bool is_valid = !hdr->valid || hdr->valid[row];
            if (hdr->own_ptrs && is_valid) 
                DF_FREE(((void **)col)[row]);
            if (!is_valid) 
                hdr->null_count--;
        }

        hdr->len = n_keep;
    }
}

static bool df__is_null_lit(const void *elem, size_t esz, bool is_str)
{
    if (is_str) 
        return *(const char *const *)elem == NULL;
    if (esz != 8) 
        return false;

    int64_t i_null = DF_NULL;
    double  f_null = (double)DF_NULL;

    return memcmp(elem, &i_null, 8) == 0 || memcmp(elem, &f_null, 8) == 0;
}

DF_API void *df__make_series(const char *name, const char *tname, const void *vals, size_t n, size_t esz)
{
    bool is_str = strchr(tname, '*') != NULL;
    void *col   = df__col_grow(NULL, n, esz);
    if (!col) 
        return NULL;

    for (size_t i = 0; i < n; i++) {
        const char *src = (const char *)vals + i * esz;

        if (df__is_null_lit(src, esz, is_str)) {
            col = df__col_push_null(col, esz);
        } else if (is_str) {
            col = df__col_push_str((char **)col, *(const char *const *)src);
        } else {
            col = df__col_grow(col, df_len(col) + 1, esz);
            memcpy((char *)col + df__hdr(col)->len * esz, src, esz);
            df__hdr(col)->len++;
        }
    }

    if (col) 
        df__hdr(col)->name = df__strdup(name);

    return col;
}

DF_API df_t *df__from_cols(void *const *cols, size_t ncols)
{
    df_t *df = df_new();
    if (!df) 
        return NULL;

    for (size_t i = 0; i < ncols; i++) {
        if (cols[i])
            df__add_col(df, df__hdr(cols[i])->name, cols[i], df__hdr(cols[i])->elem_size);
    }

    return df;
}
