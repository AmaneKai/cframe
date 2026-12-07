#ifndef DF_API_H
#define DF_API_H

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdalign.h>

#ifndef DF_API
#  ifdef DF_STATIC
#    define DF_API static
#  else
#    define DF_API extern
#  endif
#endif

typedef struct {
    char    *name;
    size_t   len;
    size_t   cap;
    size_t   elem_size;
    uint8_t *valid;
    size_t   valid_cap;
    size_t   null_count;
    bool     own_ptrs;
    bool     is_flt;
    alignas(max_align_t) char data[];
} df_col_hdr;

typedef struct {
    void **cols;
    size_t ncols;
    size_t cols_cap;
} df_t;

DF_API df_t  *df_new(void);
DF_API void   df_free(df_t *df);
DF_API size_t df_nrows(const df_t *df);
DF_API void  *df_col(const df_t *df, const char *name);
DF_API void  *df_col_at(const df_t *df, size_t idx);
DF_API void   df_print(const df_t *df, size_t max_rows);

DF_API void  *df__col_grow(void *col, size_t needed, size_t elem_size);
DF_API void  *df__col_push_null(void *col, size_t elem_size);
DF_API char **df__col_push_str(char **col, const char *s);
DF_API bool   df__col_prepare(void *col_ptr, size_t elem_size, bool is_flt);
DF_API bool   df__col_push_null_ptr(void *col_ptr, size_t elem_size, bool is_flt);
DF_API bool   df__col_push_str_ptr(char ***col_ptr, const char *s);
DF_API void   df__col_free(void *col);
DF_API bool   df__add_col(df_t *df, const char *name, void *col, size_t elem_size);
DF_API void  *df__make_series(const char *name, const void *vals, size_t n, size_t esz, bool is_str, bool is_flt);
DF_API df_t  *df__from_cols(void *const *cols, size_t ncols);
DF_API void   df__keep_rows(df_t *df, const size_t *keep, size_t n_keep);

static inline bool df__ok(bool ok) { return ok; }

#define df__hdr(a)        ((df_col_hdr *)((char *)(a) - offsetof(df_col_hdr, data)))
#define df_len(a)         ((a) ? df__hdr(a)->len : 0)
#define df_cap(a)         ((a) ? df__hdr(a)->cap : 0)
#define df_null_count(a)  ((a) ? df__hdr(a)->null_count : 0)
#define df_col_name(a)    ((a) ? df__hdr(a)->name : NULL)
#define df_is_null(a, i)  ((a) && df__hdr(a)->valid && !df__hdr(a)->valid[(i)])

#define df__is_flt(x)     _Generic((x), float: true, double: true, default: false)
#define df__is_str(x)     _Generic((x), char *: true, const char *: true, default: false)

#define df_push(a, val) \
    df__ok(df__col_prepare(&(a), sizeof(*(a)), df__is_flt(*(a))) \
        ? ((a)[df__hdr(a)->len++] = (val), true) \
        : false)

#define df_push_null(a) \
    df__col_push_null_ptr(&(a), sizeof(*(a)), df__is_flt(*(a)))

#define df_push_str(a, s) \
    df__col_push_str_ptr(&(a), (s))

#define df_col_free(a) \
    do { \
        if (a) { df__col_free(a); (a) = NULL; } \
    } while (0)

#define df_add(df, name, col) \
    df__add_col((df), (name), (col), sizeof(*(col)))

/* INT32_MIN (-2^31) converts losslessly into int32_t, int64_t, float, and double */
#define DF_NULL INT32_MIN

#define df_series(name, T, ...) \
    df__make_series((name), (const T[]){ __VA_ARGS__ }, \
                    sizeof((const T[]){ __VA_ARGS__ }) / sizeof(T), \
                    sizeof(T), df__is_str(*(const T *)0), df__is_flt(*(const T *)0))

#define df_from(...) \
    df__from_cols((void *const[]){ __VA_ARGS__ }, \
                  sizeof((void *const[]){ __VA_ARGS__ }) / sizeof(void *))

#define df_filter(df, i, expr) \
    do { \
        size_t *_df_keep = NULL; \
        for (size_t i = 0, _df_n = df_nrows(df); i < _df_n; i++) { \
            if (expr) df_push(_df_keep, i); \
        } \
        df__keep_rows((df), _df_keep, df_len(_df_keep)); \
        df_col_free(_df_keep); \
    } while (0)

#endif /* DF_API_H */
