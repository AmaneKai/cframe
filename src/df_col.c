#include "df_api.h"
#include "df_internal.h"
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
    (void)col; (void)elem_size;
    return NULL;
}



DF_API char **df__col_push_str(char **col, const char *s)
{
    (void)col; (void)s;
    return NULL;
}


DF_API void df__col_free(void *col)
{
    if (!col) return;
    df_col_hdr *hdr = df__hdr(col);

    if (hdr->type && hdr->type->free_elem) {
        for (size_t i = 0; i < hdr->len; ++i) {
            if (!hdr->valid || hdr->valid[i])
                hdr->type->free_elem((char *)col + i * hdr->elem_size);
        }
    }

    DF_FREE(hdr->name);
    DF_FREE(hdr->valid);
    DF_FREE(hdr);
}


DF_API bool df__add_col(df_t *df, const char *name, void *col, size_t elem_size, const df_type *type)
{
    (void)df; (void)name; (void)col; (void)elem_size; (void)type;
    return false;
}

