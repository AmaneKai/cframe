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
    const char *name;                                         
    int       (*fmt)(const void *elem, char *buf, size_t cap);
    int       (*cmp)(const void *a, const void *b);           
    uint64_t  (*hash)(const void *elem);                      
    void      (*copy_elem)(void *dst, const void *src);       
    void      (*free_elem)(void *elem);                       
} df_type;

typedef struct {
    char          *name;
    size_t         len;
    size_t         cap;
    size_t         elem_size;
    uint8_t       *valid;
    size_t         valid_cap;
    size_t         null_count;
    const df_type *type;
    alignas(max_align_t) char data[];
} df_col_hdr;

typedef struct {
    void **cols;
    size_t ncols;
    size_t cols_cap;
} df_t;

DF_API const df_type *df_type_i64(void);
DF_API const df_type *df_type_f64(void);
DF_API const df_type *df_type_bool(void);
DF_API const df_type *df_type_str(void);

#define DF_I64   df_type_i64()
#define DF_F64   df_type_f64()
#define DF_BOOL  df_type_bool()
#define DF_STR   df_type_str()

DF_API df_t  *df_new(void);
DF_API void   df_free(df_t *df);
DF_API size_t df_nrows(const df_t *df);
DF_API void  *df_col(const df_t *df, const char *name);
DF_API void  *df_col_at(const df_t *df, size_t idx);
DF_API void   df_print(const df_t *df, size_t max_rows);

DF_API void  *df__col_grow(void *col, size_t needed, size_t elem_size);
DF_API void  *df__col_push_null(void *col, size_t elem_size);
DF_API char **df__col_push_str(char **col, const char *s);
DF_API void   df__col_free(void *col);
DF_API bool   df__add_col(df_t *df, const char *name, void *col, size_t elem_size, const df_type *type);

#define df__hdr(a)        ((df_col_hdr *)((char *)(a) - offsetof(df_col_hdr, data)))
#define df_len(a)         ((a) ? df__hdr(a)->len : 0)
#define df_cap(a)         ((a) ? df__hdr(a)->cap : 0)
#define df_null_count(a)  ((a) ? df__hdr(a)->null_count : 0)
#define df_col_name(a)    ((a) ? df__hdr(a)->name : NULL)
#define df_is_null(a, i)  ((a) && df__hdr(a)->valid && !df__hdr(a)->valid[(i)])

#define df_push(a, val) \
    do { \
        void *_df_p = df__col_grow((a), df_len(a) + 1, sizeof(*(a))); \
        if (_df_p) { \
            (a) = _df_p; \
            (a)[df__hdr(a)->len++] = (val); \
        } \
    } while (0)

#define df_push_null(a) \
    do { \
        void *_df_p = df__col_push_null((a), sizeof(*(a))); \
        if (_df_p) (a) = _df_p; \
    } while (0)

#define df_push_str(a, s) \
    do { \
        char **_df_p = df__col_push_str((a), (s)); \
        if (_df_p) (a) = _df_p; \
    } while (0)

#define df_col_free(a) \
    do { \
        if (a) { df__col_free(a); (a) = NULL; } \
    } while (0)

#define df_add(df, name, col, type_ptr) \
    df__add_col((df), (name), (col), sizeof(*(col)), (type_ptr))

#endif /* DF_API_H */
