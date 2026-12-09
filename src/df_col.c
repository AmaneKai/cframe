#include "df_api.h"
#include "df_internal.h"
#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <ctype.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

enum {
    DF__COL_INIT_CAP    = 16,
    DF__COLS_INIT_CAP   = 8,
    DF__POOL_INIT_CAP   = 64,
    DF__POOL_MAX_UNIQUE = 4096,
};

#if defined(_MSC_VER)
static __declspec(thread) char df__errbuf[256];
static __declspec(thread) void *df__set_col;
static __declspec(thread) size_t df__set_row_idx;
#else
static _Thread_local char df__errbuf[256];
static _Thread_local void *df__set_col;
static _Thread_local size_t df__set_row_idx;
#endif

DF_API const char *df_error(void)
{
    return df__errbuf;
}

DF_API void df__clear_error(void)
{
    df__errbuf[0] = '\0';
}

DF_API void df__set_error(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(df__errbuf, sizeof(df__errbuf), fmt, ap);
    va_end(ap);
#ifdef DF_EXIT_ON_ERROR
    fprintf(stderr, "df error: %s\n", df__errbuf);
    exit(EXIT_FAILURE);
#endif
}

static const char *df__type_name(df_type type)
{
    static const char *const names[] = {
        "other", "bool", "char", "signed char", "unsigned char", "short",
        "unsigned short", "int", "unsigned int", "long", "unsigned long",
        "long long", "unsigned long long", "float", "double", "string",
        "df_date", "df_datetime"
    };

    /* Name the 64-bit types as code writes them: int64_t is "long" on one
     * system and "long long" on another. */
    if (type == df__type((int64_t)0))
        return "int64_t";
    if (type == df__type((uint64_t)0))
        return "uint64_t";

    return (size_t)type < sizeof(names) / sizeof(*names) ? names[type] : "unknown";
}

static void df__init_type_flags(df_col_hdr *h, df_type type)
{
    h->type = type;
    h->time_kind = df__time_kind_of(type);
    h->own_ptrs = type == DF_T_STR;
    h->is_flt = type == DF_T_FLOAT || type == DF_T_DOUBLE;
    h->is_uns = type == DF_T_BOOL || type == DF_T_UCHAR || type == DF_T_USHORT
             || type == DF_T_UINT || type == DF_T_ULONG || type == DF_T_ULLONG
             || (type == DF_T_CHAR && (char)-1 > 0);
}

DF__PRIV bool df__grow_valid(df_col_hdr *hdr, size_t new_cap)
{
    if (!hdr || !hdr->valid || hdr->valid_cap >= new_cap)
        return true;

    uint8_t *v = (uint8_t *)DF_REALLOC(hdr->valid, new_cap);
    if (!v) 
        return false;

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

DF_API void *df__col_grow(void *col, size_t needed, size_t elem_size)
{
    df_col_hdr *hdr = col ? df__hdr(col) : NULL;
    size_t cap = hdr ? hdr->cap : 0;

    if (!hdr || cap < needed) {
        size_t new_cap = df__grow_cap(cap, needed, DF__COL_INIT_CAP);

        size_t total = df__col_bytes(new_cap, elem_size);
        if (!total) {
            df__set_error("the column is too large");
            return NULL;
        }

        if (!df__grow_valid(hdr, new_cap)) {
            df__set_error("out of memory");
            return NULL;
        }

        df_col_hdr *new_hdr = (df_col_hdr *)DF_REALLOC(hdr, total);
        if (!new_hdr) {
            df__set_error("out of memory");
            return NULL;
        }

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

static bool df__ensure_valid(df_col_hdr *hdr)
{
    if (hdr->valid) 
        return true;

    uint8_t *v = (uint8_t *)DF_MALLOC(hdr->cap);
    if (!v) {
        df__set_error("out of memory");
        return false;
    }

    memset(v, 1, hdr->cap);
    hdr->valid = v;
    hdr->valid_cap = hdr->cap;

    return true;
}

DF_API void *df__col_push_null(void *col, size_t elem_size)
{
    size_t len = df_len(col);

    if (col && !df__ensure_valid(df__hdr(col)))
        return NULL;

    col = df__col_grow(col, len + 1, elem_size);
    if (!col) 
        return NULL;

    df_col_hdr *hdr = df__hdr(col);

    if (!hdr->valid && !df__ensure_valid(hdr)) {
        df__col_free(col);
        return NULL;
    }

    memset((char *)col + len * elem_size, 0, elem_size);
    hdr->valid[len] = 0;
    hdr->null_count++;
    hdr->len++;

    return col;
}

static size_t df__str_hash(const char *s)
{
    uint64_t h = 14695981039346656037ULL;
    for (; *s; s++) {
        h ^= (unsigned char)*s;
        h *= 1099511628211ULL;
    }
    return (size_t)h;
}

static bool df__pool_grow(df__pool *pool)
{
    if (pool->cap > SIZE_MAX / 2)
        return false;

    size_t cap = pool->cap ? pool->cap * 2 : DF__POOL_INIT_CAP;
    if (cap > SIZE_MAX / sizeof(char *))
        return false;

    char **slots = (char **)DF_CALLOC(cap, sizeof(char *));
    if (!slots)
        return false;

    for (size_t i = 0; i < pool->cap; i++) {
        char *s = pool->slots[i];
        if (!s)
            continue;

        size_t at = df__str_hash(s) & (cap - 1);
        while (slots[at])
            at = (at + 1) & (cap - 1);
        slots[at] = s;
    }

    DF_FREE(pool->slots);
    pool->slots = slots;
    pool->cap = cap;
    return true;
}

DF__PRIV void df__pool_free(df__pool *pool)
{
    DF_FREE(pool->slots);
    pool->slots = NULL;
    pool->cap = pool->count = 0;
}

/* Return a reference to a string equal to s: a shared one, or a new copy.
 * The caller must store it in a column and keep it there while the pool lives. */
DF__PRIV char *df__pool_get(df__pool *pool, const char *s)
{
    pool->seen++;
    if (!pool->off && pool->count > DF__POOL_MAX_UNIQUE && pool->count > pool->seen / 2) {
        df__pool_free(pool);
        pool->off = true;
    }
    if (pool->off || (pool->count * 2 >= pool->cap && !df__pool_grow(pool)))
        return df__str_new(s);

    size_t at = df__str_hash(s) & (pool->cap - 1);
    while (pool->slots[at]) {
        if (strcmp(pool->slots[at], s) == 0)
            return df__str_retain(pool->slots[at]);
        at = (at + 1) & (pool->cap - 1);
    }

    char *copy = df__str_new(s);
    if (copy) {
        pool->slots[at] = copy;
        pool->count++;
    }
    return copy;
}

static size_t df__str_hash_n(const char *s, size_t n)
{
    uint64_t h = 14695981039346656037ULL;
    for (size_t i = 0; i < n; i++) {
        h ^= (unsigned char)s[i];
        h *= 1099511628211ULL;
    }
    return (size_t)h;
}

/* The same as df__pool_get for the first n bytes of s, which need no NUL. */
DF__PRIV char *df__pool_get_n(df__pool *pool, const char *s, size_t n)
{
    pool->seen++;
    if (!pool->off && pool->count > DF__POOL_MAX_UNIQUE && pool->count > pool->seen / 2) {
        df__pool_free(pool);
        pool->off = true;
    }
    if (pool->off || (pool->count * 2 >= pool->cap && !df__pool_grow(pool)))
        return df__str_new_n(s, n);

    size_t at = df__str_hash_n(s, n) & (pool->cap - 1);
    while (pool->slots[at]) {
        /* strncmp stops at a shorter string's NUL, so it never reads past that string. */
        if (strncmp(pool->slots[at], s, n) == 0 && pool->slots[at][n] == '\0')
            return df__str_retain(pool->slots[at]);
        at = (at + 1) & (pool->cap - 1);
    }

    char *copy = df__str_new_n(s, n);
    if (copy) {
        pool->slots[at] = copy;
        pool->count++;
    }
    return copy;
}

/* Add a string that the caller already holds a reference to. The column takes
 * that reference. On failure the reference is released. */
DF__PRIV char **df__col_push_owned(char **col, char *s)
{
    char **grown = (char **)df__col_grow(col, df_len(col) + 1, sizeof(char *));
    if (!grown) {
        df__str_release(s);
        return NULL;
    }

    df_col_hdr *hdr = df__hdr(grown);
    hdr->own_ptrs = true;
    grown[hdr->len++] = s;

    return grown;
}

DF_API char **df__col_push_str(char **col, const char *s)
{
    if (!s) {
        char **c = (char **)df__col_push_null(col, sizeof(char *));
        if (c) 
            df__hdr(c)->own_ptrs = true;

        return c;
    }

    char *copy = df__str_new(s);
    if (!copy) {
        df__set_error("out of memory");
        return NULL;
    }

    return df__col_push_owned(col, copy);
}

/* A push can move a column, so it needs the only pointer to the column,
 * and the pointer type must match the stored type. */
static bool df__can_push(void *col, size_t elem_size, df_type type)
{
    if (!col)
        return true;

    df_col_hdr *hdr = df__hdr(col);
    bool owned = hdr->in_frame;
    bool matches = hdr->type == type && hdr->elem_size == elem_size;

    if (owned)
        df__set_error("push: a dataframe owns column '%s'", hdr->name ? hdr->name : "");
    else if (!matches)
        df__set_error("push: the pointer type does not match the column type");

    DF_ASSERT(!owned && "push to a column that a dataframe owns");
    DF_ASSERT(matches && "push with the wrong column type");

    return !owned && matches;
}

DF_API bool df__col_prepare(void *col_ptr, size_t elem_size, df_type type, bool is_flt, bool is_uns)
{
    if (!col_ptr)
        return false;

    void *col = NULL;
    memcpy(&col, col_ptr, sizeof(void *));
    if (!df__can_push(col, elem_size, type))
        return false;

    void *grown = df__col_grow(col, df_len(col) + 1, elem_size);
    if (!grown) 
        return false;

    df__hdr(grown)->type = type;
    df__hdr(grown)->time_kind = df__time_kind_of(type);
    df__hdr(grown)->is_flt = is_flt;
    df__hdr(grown)->is_uns = is_uns;
    memcpy(col_ptr, &grown, sizeof(void *));

    return true;
}

DF_API bool df__col_push_null_ptr(void *col_ptr, size_t elem_size, df_type type,
                                  bool is_flt, bool is_uns)
{
    if (!col_ptr)
        return false;

    void *col = NULL;
    memcpy(&col, col_ptr, sizeof(void *));
    if (!df__can_push(col, elem_size, type))
        return false;

    void *grown = df__col_push_null(col, elem_size);
    if (!grown) 
        return false;

    df__hdr(grown)->type = type;
    df__hdr(grown)->time_kind = df__time_kind_of(type);
    df__hdr(grown)->is_flt = is_flt;
    df__hdr(grown)->is_uns = is_uns;
    if (type == DF_T_STR)
        df__hdr(grown)->own_ptrs = true;

    memcpy(col_ptr, &grown, sizeof(void *));

    return true;
}

static const char *df__text_item_end(const char *p)
{
    int depth = 0;
    char quote = 0;

    for (; *p; p++) {
        if (quote) {
            if (*p == '\\' && p[1]) 
                p++;
            else if (*p == quote) 
                quote = 0;

            continue;
        }
        if (*p == '"' || *p == '\'') 
            quote = *p;
        else if (*p == '(' || *p == '{' || *p == '[') 
            depth++;
        else if (*p == ')' || *p == '}' || *p == ']') 
            depth--;
        else if (*p == ',' && depth == 0) 
            break;
    }

    return p;
}

DF__PRIV bool df__text_is_null(const char *start, const char *end)
{
    for (;;) {
        while (start < end && *start == ' ')
            start++;
        while (end > start && end[-1] == ' ')
            end--;

        bool wrapped = end - start >= 2 &&
                       ((*start == '(' && end[-1] == ')') ||
                        (*start == '{' && end[-1] == '}'));
        if (!wrapped)
            break;

        start++;
        end--;
    }

    return end - start == 8 && memcmp(start, "00000000", 8) == 0;
}

static size_t df__text_count(const char *text)
{
    size_t n = 0;
    const char *p = text;

    while (*p) {
        const char *end = df__text_item_end(p);
        const char *q = p;
        while (q < end && *q == ' ') 
            q++;

        if (q < end || *end) 
            n++;

        p = *end ? end + 1 : end;
    }

    return n;
}

static inline bool df__is_ident_char(char c)
{
    return isalnum((unsigned char)c) || c == '_' || c == '.';
}

/* True if DF_NULL is only a part of the value, as in `x ? DF_NULL : 7`.
 * The text check cannot see which branch ran, so such a value is refused. */
static bool df__text_hides_null(const char *start, const char *end)
{
    if (df__text_is_null(start, end))
        return false;

    char quote = 0;
    for (const char *p = start; p < end; p++) {
        if (quote) {
            if (*p == '\\' && p + 1 < end)
                p++;
            else if (*p == quote)
                quote = 0;

            continue;
        }
        if (*p == '"' || *p == '\'') {
            quote = *p;
            continue;
        }
        if (end - p < 8 || memcmp(p, "00000000", 8) != 0)
            continue;

        bool joined_before = p > start && df__is_ident_char(p[-1]);
        bool joined_after  = p + 8 < end && df__is_ident_char(p[8]);
        if (!joined_before && !joined_after)
            return true;
    }

    return false;
}

DF__PRIV bool df__refuse_hidden_null(const char *start, const char *end)
{
    if (!df__text_hides_null(start, end))
        return false;

    df__set_error("DF_NULL inside an expression is not a null; use df_push_null or df_set_null");
    DF_ASSERT(!"DF_NULL inside an expression");

    return true;
}

DF_API bool df__set_begin(void *col, size_t row, size_t elem_size, df_type type,
                          const char *val_text)
{
    if (!col) {
        df__set_error("df_set: the column is NULL");
        return false;
    }

    df_col_hdr *hdr = df__hdr(col);
    if (hdr->type != type || hdr->elem_size != elem_size) {
        df__set_error("df_set: column '%s' holds %s, not %s", hdr->name ? hdr->name : "",
                      df__type_name(hdr->type), df__type_name(type));
        return false;
    }
    if (row >= hdr->len) {
        df__set_error("df_set: row %zu is past the end (%zu rows)", row, hdr->len);
        return false;
    }
    /* Refuse before the macro writes the value, so the row keeps its old value. */
    const char *text_end = val_text + strlen(val_text);
    if (df__refuse_hidden_null(val_text, text_end))
        return false;
    /* A null needs the flags. Make them now: a failure later would leave the new value. */
    if (df__text_is_null(val_text, text_end) && !df__ensure_valid(hdr)) {
        df__set_error("out of memory");
        return false;
    }

    hdr->pending_row = row;

    hdr->pending = NULL;
    if (hdr->own_ptrs)
        hdr->pending = ((void **)col)[row];

    df__set_col = col;
    df__set_row_idx = row;

    return true;
}

/* The macro has written the new value into the row. Take ownership of it. */
static bool df__set_commit(void *col, bool is_str, const char *val_text)
{
    size_t row = df__hdr(col)->pending_row;
    df_col_hdr *hdr = df__hdr(col);
    char *slot = (char *)col + row * hdr->elem_size;
    const char *text_end = val_text + strlen(val_text);
    bool was_null = hdr->valid && !hdr->valid[row];
    char *old = (char *)hdr->pending;
    hdr->pending = NULL;

    bool is_null = df__text_is_null(val_text, text_end)
                || (is_str && *(char **)slot == NULL);

    /* Only a string NULL can still need the flags here, and its old value comes back. */
    if (is_null && !df__ensure_valid(hdr)) {
        if (is_str)
            *(char **)slot = old;
        if (was_null)
            memset(slot, 0, hdr->elem_size);

        return false;
    }

    if (is_null) {
        memset(slot, 0, hdr->elem_size);
        if (!was_null)
            hdr->null_count++;
        hdr->valid[row] = 0;
    } else {
        if (is_str) {
            /* Copy before the free: the new value can be the old string. */
            char *copy = df__str_new(*(const char *const *)slot);
            if (!copy) {
                *(char **)slot = old;
                df__set_error("out of memory");
                return false;
            }
            *(char **)slot = copy;
        }
        if (was_null) {
            if (hdr->null_count > 0)
                hdr->null_count--;
            hdr->valid[row] = 1;
        }
    }

    df__str_release(old);
    return true;
}

DF_API void *df__set_slot(void)
{
    return (char *)df__set_col + df__set_row_idx * df__hdr(df__set_col)->elem_size;
}

DF_API size_t df__set_row(void)
{
    return df__set_row_idx;
}

DF_API bool df__set_commit_cur(bool is_str, const char *val_text)
{
    void *col = df__set_col;
    df__set_col = NULL;
    return df__set_commit(col, is_str, val_text);
}

DF_API bool df__col_commit(void *col, bool is_str, const char *val_text)
{
    df_col_hdr *hdr = df__hdr(col);
    char *slot = (char *)col + hdr->len * hdr->elem_size;
    if (is_str) 
        hdr->own_ptrs = true;

    if (df__refuse_hidden_null(val_text, val_text + strlen(val_text)))
        return false;

    bool is_null = df__text_is_null(val_text, val_text + strlen(val_text))
                || (is_str && *(char **)slot == NULL);

    if (is_null) {
        if (!df__ensure_valid(hdr)) 
            return false;

        memset(slot, 0, hdr->elem_size);
        hdr->valid[hdr->len] = 0;
        hdr->null_count++;
    } else if (is_str) {
        char *copy = df__str_new(*(const char *const *)slot);
        if (!copy) {
            df__set_error("out of memory");
            return false;
        }

        *(char **)slot = copy;
    }

    hdr->len++;

    return true;
}

DF_API bool df_set_null(void *col, size_t row)
{
    if (!col) {
        df__set_error("df_set_null: the column is NULL");
        return false;
    }

    df_col_hdr *hdr = df__hdr(col);
    if (row >= hdr->len) {
        df__set_error("df_set_null: row %zu is past the end (%zu rows)", row, hdr->len);
        return false;
    }
    if (hdr->valid && !hdr->valid[row]) 
        return true;
    if (!df__ensure_valid(hdr)) 
        return false;

    char *elem = (char *)col + row * hdr->elem_size;
    if (hdr->own_ptrs) 
        df__str_release(*(char **)elem);

    memset(elem, 0, hdr->elem_size);

    hdr->valid[row] = 0;
    hdr->null_count++;

    return true;
}

DF_API void df__col_free(void *col)
{
    if (!col) 
        return;

    df_col_hdr *hdr = df__hdr(col);

    if (hdr->own_ptrs) {
        for (size_t i = 0; i < hdr->len; ++i) {
            if (!hdr->valid || hdr->valid[i])
                df__str_release(((char **)col)[i]);
        }
    }

    DF_FREE(hdr->name);
    DF_FREE(hdr->valid);
    DF_FREE(hdr);
}

/* Free a column that no dataframe owns, and set the caller's pointer to NULL. */
DF_API void df__col_release(void *col_ptr)
{
    if (!col_ptr)
        return;

    void *col = NULL;
    memcpy(&col, col_ptr, sizeof(void *));
    if (!col)
        return;

    bool owned = df__hdr(col)->in_frame;
    DF_ASSERT(!owned && "df_col_free on a column that a dataframe owns");
    if (owned)
        return;

    df__col_free(col);
    col = NULL;
    memcpy(col_ptr, &col, sizeof(void *));
}

/* An empty column with room for exactly n elements. NULL if n is 0. */
DF_API void *df__col_reserve(size_t n, size_t elem_size, df_type type)
{
    if (n == 0)
        return NULL;

    size_t total = df__col_bytes(n, elem_size);
    df_col_hdr *hdr = total ? (df_col_hdr *)DF_MALLOC(total) : NULL;
    if (!hdr) {
        df__set_error("out of memory");
        return NULL;
    }

    memset(hdr, 0, offsetof(df_col_hdr, data));
    hdr->cap = n;
    hdr->elem_size = elem_size;
    df__init_type_flags(hdr, type);

    return hdr->data;
}

DF_API df_t *df_new(void)
{
    df_t *df = (df_t *)DF_CALLOC(1, sizeof(df_t));
    if (!df)
        df__set_error("out of memory");

    return df;
}

DF_API bool df_ok(const df_t *df)
{
    return df && !df->failed;
}

DF_API void df__fail(df_t *df)
{
    if (!df)
        return;

    if (!df->failed)
        snprintf(df->error, sizeof(df->error), "%s", df__errbuf);
    df->failed = true;
}

DF_API const char *df_error_of(const df_t *df)
{
    return df ? df->error : df__errbuf;
}

static bool df__attach_col(df_t *df, const char *name, void *col, size_t elem_size,
                           df_type type)
{
    /* A column has one owner, and its type must match the pointer type. */
    if (df__hdr(col)->in_frame) {
        df__set_error("column '%s': a dataframe already owns it", name);
        return false;
    }
    if (df__hdr(col)->type != type || df__hdr(col)->elem_size != elem_size) {
        df__set_error("column '%s': the pointer type does not match the column type", name);
        return false;
    }
    if (df->ncols > 0 && df_len(col) != df_nrows(df)) {
        df__set_error("column '%s' has %zu rows, the dataframe has %zu",
                      name, df_len(col), df_nrows(df));
        return false;
    }
    /* Empty names can repeat: CSV files often have unnamed columns. */
    for (size_t i = 0; *name && i < df->ncols; i++) {
        const char *other = df_col_name(df->cols[i]);
        if (other && strcmp(other, name) == 0) {
            df__set_error("duplicate column name '%s'", name);
            return false;
        }
    }

    df_col_hdr *hdr = df__hdr(col);
    char *name_copy = (hdr->name == name) ? hdr->name : df__strdup(name);
    if (!name_copy) {
        df__set_error("out of memory");
        return false;
    }

    if (df->ncols >= df->cols_cap) {
        size_t new_cap = df__grow_cap(df->cols_cap, df->ncols + 1, DF__COLS_INIT_CAP);
        void **p = new_cap <= SIZE_MAX / sizeof(void *)
            ? (void **)DF_REALLOC(df->cols, new_cap * sizeof(void *))
            : NULL;

        if (!p) {
            if (name_copy != hdr->name)
                DF_FREE(name_copy);
            df__set_error("out of memory");
            return false;
        }

        df->cols = p;
        df->cols_cap = new_cap;
    }

    if (hdr->name != name_copy) 
        DF_FREE(hdr->name);

    hdr->name = name_copy;
    hdr->in_frame = true;
    df->cols[df->ncols++] = col;

    return true;
}

static bool df__add_col_impl(df_t *df, const char *name, void *col, size_t elem_size,
                             df_type type)
{
    if (!df || !name) {
        df__set_error("df_add: no %s", df ? "column name" : "dataframe");
        return false;
    }

    /* Size 0 means a void * column: the header knows the size and type. */
    if (!elem_size) {
        if (!col) {
            df__set_error("df_add: a NULL void * column has no type");
            return false;
        }

        elem_size = df__hdr(col)->elem_size;
        type = df__hdr(col)->type;
    }

    if (col)
        return df__attach_col(df, name, col, elem_size, type);

    /* A NULL typed pointer adds an empty column. Free it if the add fails. */
    void *empty = df__col_grow(NULL, 0, elem_size);
    if (!empty)
        return false;

    df__init_type_flags(df__hdr(empty), type);
    if (df__attach_col(df, name, empty, elem_size, type))
        return true;

    df__col_free(empty);
    return false;
}

DF_API bool df__add_col(df_t *df, const char *name, void *col, size_t elem_size, df_type type)
{
    if (df__add_col_impl(df, name, col, elem_size, type))
        return true;

    df__fail(df);
    return false;
}

static void *df__col_lookup(const df_t *df, const char *name)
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

static void *df__col_checked(void *col, df_type type, size_t elem_size)
{
    if (!col)
        return NULL;

    df_col_hdr *hdr = df__hdr(col);
    if (hdr->type != type || hdr->elem_size != elem_size) {
        df__set_error("column '%s' holds %s, not %s", hdr->name ? hdr->name : "",
                      df__type_name(hdr->type), df__type_name(type));
        return NULL;
    }

    return col;
}

DF_API void *df__col_find(const df_t *df, const char *name, df_type type, size_t elem_size)
{
    void *col = df__col_lookup(df, name);
    if (!col)
        df__set_error("no column '%s'", name ? name : "(null)");

    return df__col_checked(col, type, elem_size);
}

DF_API void *df__col_at(const df_t *df, size_t idx, df_type type, size_t elem_size)
{
    if (!df || idx >= df->ncols) {
        df__set_error("no column at index %zu", idx);
        return NULL;
    }

    return df__col_checked(df->cols[idx], type, elem_size);
}

DF_API void *df__col_require(df_t *df, const char *name, df_type type, size_t elem_size)
{
    void *col = df__col_find(df, name, type, elem_size);
    if (!col)
        df__fail(df);
    return col;
}

DF_API bool df__format(df__text *t, const char *fmt, ...)
{
    for (;;) {
        va_list ap;
        va_start(ap, fmt);
        int n = vsnprintf(t->p, t->cap, fmt, ap);
        va_end(ap);
        if (n < 0) {
            df__set_error("df_derive_format: bad format");
            return false;
        }
        if ((size_t)n < t->cap)
            return true;

        char *p = (char *)DF_REALLOC(t->p, (size_t)n + 1);
        if (!p) {
            df__set_error("out of memory");
            return false;
        }
        t->p = p;
        t->cap = (size_t)n + 1;
    }
}

DF_API void df__text_free(df__text *t)
{
    DF_FREE(t->p);
    t->p = NULL;
    t->cap = 0;
}

DF_API df_type df_col_type(const df_t *df, size_t idx)
{
    if (!df || idx >= df->ncols) {
        df__set_error("no column at index %zu", idx);
        return DF_T_OTHER;
    }
    return df__hdr(df->cols[idx])->type;
}

DF_API void df_set_failed(df_t *df, const char *message)
{
    df__set_error("%s", message ? message : "failed");
    df__fail(df);
}

DF_API bool df__replace_col(df_t *df, const char *name, void *col, size_t elem_size, df_type type)
{
    size_t at = SIZE_MAX;
    for (size_t c = 0; df && name && c < df->ncols; c++) {
        const char *other = df_col_name(df->cols[c]);
        if (other && strcmp(other, name) == 0) {
            at = c;
            break;
        }
    }
    if (at == SIZE_MAX) {
        df__set_error("df_replace: no column '%s'", name ? name : "(null)");
        df__fail(df);
        return false;
    }
    /* A NULL pointer is an empty column, which fits an empty dataframe. */
    void *made = NULL;
    if (!col && elem_size && df_nrows(df) == 0) {
        col = made = df__col_grow(NULL, 0, elem_size);
        if (!made) {
            df__fail(df);
            return false;
        }
        df__init_type_flags(df__hdr(made), type);
    }
    if (col && !elem_size) {
        elem_size = df__hdr(col)->elem_size;
        type = df__hdr(col)->type;
    }

    df_col_hdr *h = col ? df__hdr(col) : NULL;
    char *copy = NULL;
    if (!h || h->in_frame || h->type != type || h->elem_size != elem_size
        || h->len != df_nrows(df)) {
        df__set_error("df_replace: column '%s' needs a free column of %zu rows",
                      name, df_nrows(df));
    } else {
        copy = df__strdup(name);
        if (!copy)
            df__set_error("out of memory");
    }
    if (!copy) {
        df__col_free(made);
        df__fail(df);
        return false;
    }

    DF_FREE(h->name);
    h->name = copy;
    h->in_frame = true;
    df__col_free(df->cols[at]);
    df->cols[at] = col;
    return true;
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

DF_API void *df__make_series(const char *name, const char *vals_text, const void *vals,
                             size_t n, size_t esz, df_type type, bool is_str,
                             bool is_flt, bool is_uns)
{
    if (!name) {
        df__set_error("df_series: no column name");
        return NULL;
    }
    if (df__text_count(vals_text) != n) {
        df__set_error("df_series: cannot read the value list");
        return NULL;
    }

    void *col = df__col_grow(NULL, n, esz);
    if (!col) 
        return NULL;

    df_col_hdr *hdr = df__hdr(col);
    hdr->own_ptrs = is_str;
    hdr->is_flt   = is_flt;
    hdr->is_uns   = is_uns;

    const char *text = vals_text;

    for (size_t i = 0; i < n; i++) {
        const char *src = (const char *)vals + i * esz;
        const char *text_end = df__text_item_end(text);
        if (df__refuse_hidden_null(text, text_end)) {
            df__col_free(col);
            return NULL;
        }

        bool is_null = df__text_is_null(text, text_end);
        text = *text_end ? text_end + 1 : text_end;
        void *next;

        if (is_null || (is_str && *(const char *const *)src == NULL)) {
            next = df__col_push_null(col, esz);
        } else if (is_str) {
            next = df__col_push_str((char **)col, *(const char *const *)src);
        } else {
            next = df__col_grow(col, df_len(col) + 1, esz);
            if (next) {
                memcpy((char *)next + df__hdr(next)->len * esz, src, esz);
                df__hdr(next)->len++;
            }
        }

        if (!next) {
            df__col_free(col);
            return NULL;
        }

        col = next;
    }

    hdr = df__hdr(col);
    hdr->type = type;
    hdr->time_kind = df__time_kind_of(type);
    hdr->name = df__strdup(name);
    if (!hdr->name) {
        df__set_error("out of memory");
        df__col_free(col);
        return NULL;
    }

    return col;
}

DF_API bool df__add_series(df_t *df, void *col)
{
    if (!col) {
        df__fail(df);
        return false;
    }

    df_col_hdr *hdr = df__hdr(col);
    if (!df__add_col(df, hdr->name, col, hdr->elem_size, hdr->type)) {
        df__col_free(col);
        return false;
    }

    return true;
}

/* Free each column once. A dataframe frees the columns that it owns. */
static void df__free_unowned(void *const *cols, size_t ncols)
{
    for (size_t j = 0; j < ncols; j++) {
        bool seen = false;
        for (size_t k = 0; k < j; k++)
            seen = seen || cols[k] == cols[j];

        if (cols[j] && !seen && !df__hdr(cols[j])->in_frame)
            df__col_free(cols[j]);
    }
}

DF_API df_t *df__from_cols(void *const *cols, size_t ncols)
{
    df_t *df = df_new();
    if (!df) {
        df__free_unowned(cols, ncols);
        return NULL;
    }

    for (size_t i = 0; i < ncols; i++) {
        if (!cols[i] || !df__hdr(cols[i])->name) {
            df__set_error(cols[i] ? "df_from: column %zu has no name"
                                  : "df_from: column %zu is NULL", i);
        }

        if (!cols[i] || !df__add_col(df, df__hdr(cols[i])->name, cols[i],
                                     df__hdr(cols[i])->elem_size, df__hdr(cols[i])->type)) {
            df__free_unowned(cols, ncols);
            df_free(df);
            return NULL;
        }
    }

    return df;
}

static void df__col_keep_rows(void *col_raw, const size_t *keep, size_t n_keep)
{
    char *col = (char *)col_raw;
    df_col_hdr *hdr = df__hdr(col);
    size_t esz = hdr->elem_size;
    size_t k = 0;

    /* Plain values, with or without nulls, and nothing to release: move only the rows that stay.
     * keep is in ascending order, so a row never moves onto one not yet moved. */
    if (!hdr->own_ptrs) {
        size_t nulls = 0;
        for (; k < n_keep; k++) {
            size_t from = keep[k];
            if (from != k) {
                if (esz == 8)
                    memcpy(col + k * 8, col + from * 8, 8);
                else if (esz == 4)
                    memcpy(col + k * 4, col + from * 4, 4);
                else
                    memmove(col + k * esz, col + from * esz, esz);
            }
            if (hdr->valid) {
                hdr->valid[k] = hdr->valid[from];
                nulls += !hdr->valid[k];
            }
        }
        if (hdr->valid)
            hdr->null_count = nulls;
        hdr->len = n_keep;
        return;
    }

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
            df__str_release(((char **)col)[row]);
        if (!is_valid && hdr->null_count > 0)
            hdr->null_count--;
    }

    hdr->len = k;
}

DF_API void df__keep_rows(df_t *df, const size_t *keep, size_t n_keep)
{
    if (!df || (n_keep > 0 && !keep))
        return;

    for (size_t c = 0; c < df->ncols; c++)
        df__col_keep_rows(df->cols[c], keep, n_keep);
}

DF_API bool df_shrink(df_t *df)
{
    if (!df) {
        df__set_error("df_shrink: no dataframe");
        return false;
    }

    bool ok = true;

    for (size_t c = 0; c < df->ncols; c++) {
        df_col_hdr *hdr = df__hdr(df->cols[c]);
        size_t cap = hdr->len ? hdr->len : 1;
        if (hdr->cap <= cap)
            continue;

        df_col_hdr *small = (df_col_hdr *)DF_REALLOC(hdr, df__col_bytes(cap, hdr->elem_size));
        if (!small) {
            ok = false;
            df__set_error("out of memory");
            continue;
        }

        small->cap = cap;
        df->cols[c] = small->data;

        if (small->valid) {
            uint8_t *v = (uint8_t *)DF_REALLOC(small->valid, cap);
            if (v) {
                small->valid = v;
                small->valid_cap = cap;
            }
        }
    }

    return ok;
}
