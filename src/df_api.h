#ifndef DF_API_H
#define DF_API_H

/*
 * ============================================================================
 *  HOW TO USE CFRAMES
 * ============================================================================
 *
 *  1. SETUP. Copy df.h into your project. In ONE .c file:
 *
 *         #define DF_IMPLEMENTATION
 *         #include "df.h"
 *
 *     Other files include df.h without the define. You need C11 (gcc, clang,
 *     or MSVC with /std:c11 /Zc:preprocessor). C++ is not supported.
 *
 *  2. FIRST PROGRAM
 *
 *         df_t *df = df_read("trips.csv");             // CSV or Parquet
 *         if (!df) { puts(df_error()); return 1; }
 *
 *         double *fare = df_col(df, "fare", double);   // a plain C array
 *         if (!fare) { puts(df_error()); return 1; }
 *         df_filter(df, i, !df_is_null(fare, i) && fare[i] > 0);
 *
 *         df_t *g = df_summarize(df, DF_COLS("city"),
 *                                df_count("n"), df_mean("fare", "avg"));
 *         df_print(g, 10);
 *         df_free(g);
 *         df_free(df);
 *
 *  3. COLUMNS are typed arrays. Read with col[i], for i < df_len(col).
 *     A null reads as 0 or NULL, so test df_is_null(col, i) first.
 *     The type must match: a CSV integer column is int64_t, a CSV decimal
 *     column is double, text is char *. Parquet columns keep their own width.
 *     Change a value with df_set(col, row, value). Do not assign to a null row
 *     or to a string with "=", and treat string text as read-only.
 *
 *  4. ERRORS. For a script, define DF_EXIT_ON_ERROR before the include: any
 *     failure prints its message and ends the program, so you check nothing.
 *
 *         #define DF_EXIT_ON_ERROR
 *         #define DF_IMPLEMENTATION
 *         #include "df.h"
 *
 *         df_t *df = df_read_csv("data.csv");      // never NULL here
 *
 *     Without it, check for failures yourself.
 *
 *     A function that fails returns false or NULL, and df_error()
 *     says why. A function that changes a dataframe in place also marks it, so
 *     you can run several steps and check once:
 *
 *         df_sort(df, "fare", DF_DESC);
 *         df_head(df, 100);
 *         df_derive(df, "twice", double, i, 2 * fare[i]);
 *         if (!df_ok(df)) puts(df_error());
 *
 *     A programming mistake (a push of the wrong type, or to a column that a
 *     dataframe owns) calls DF_ASSERT, which stops the program.
 *
 *  5. MEMORY. Free a dataframe with df_free; it frees its columns. Free a
 *     column that is in no dataframe with df_col_free. A dataframe that a
 *     function returns (df_read, df_clone, df_join, df_summarize) is yours.
 *
 *  6. WHAT IS HERE
 *     Make       df_new df_from df_series df_push df_add df_derive df_append
 *                df_replace df_derive_replace df_derive_format df_set_failed
 *                df_error_of
 *     Files      df_read df_read_csv[_opts] df_read_parquet[_opts]
 *                df_write_csv[_opts]; print with df_print[_with]
 *     Rows       df_filter df_head df_tail df_slice df_sort df_top
 *     Big files  df_chunks_csv df_chunks_parquet, and the "where" read option
 *     Windows    df_window with df_cumsum df_rank df_lag df_rolling_mean ...
 *     Columns    df_col df_select df_drop df_rename df_set df_clone
 *     Nulls      df_is_null df_set_null df_fill_null df_fill_null_from df_drop_nulls
 *     Analysis   df_describe df_col_sum/mean/min/max/std/median/quantile (all give a df_val)
 *                df_summarize df_groupby df_join df_join_on
 *     Text/dates df_str_trim/lower/upper df_date df_datetime df_parse_date
 *                df_parse_datetime df_year ... df_weekday
 *
 *     Options before the include: DF_EXIT_ON_ERROR (see 4 above), DF_STATIC,
 *     DF_ASSERT, and DF_MALLOC,
 *     DF_REALLOC, DF_CALLOC, DF_FREE (define all four together).
 *     Full reference: https://github.com/AmaneKai/cframe/blob/master/docs/api.md
 * ============================================================================
 */

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdalign.h>
#include <math.h>

#define DF_VERSION_MAJOR 0
#define DF_VERSION_MINOR 0
#define DF_VERSION_PATCH 1
#define DF_VERSION       "0.0.1"

#ifndef DF_ASSERT
#  include <assert.h>
#  define DF_ASSERT(x) assert(x)
#endif

#ifndef DF_API
#  ifdef DF_STATIC
#    define DF_API static inline   /* no warning for the functions you do not call */
#  else
#    define DF_API extern
#  endif
#endif

/* Names that start with df__ are private. They are declared at the end of this
 * file; some macros below use them. */

/* ==================== Types ==================== */

/* A dataframe: a list of named columns of the same length. Read the fields if
 * you need them, but do not change them. */
typedef struct {
    void **cols;
    size_t ncols;
    size_t cols_cap;
    bool failed;          /* see df_ok */
    char error[256];      /* the first failure message, see df_error_of */
} df_t;

/* The element type of a column. All other types, such as structs, are DF_T_OTHER. */
typedef enum {
    DF_T_OTHER, DF_T_BOOL, DF_T_CHAR, DF_T_SCHAR, DF_T_UCHAR,
    DF_T_SHORT, DF_T_USHORT, DF_T_INT, DF_T_UINT, DF_T_LONG, DF_T_ULONG,
    DF_T_LLONG, DF_T_ULLONG, DF_T_FLOAT, DF_T_DOUBLE, DF_T_STR,
    DF_T_DATE, DF_T_DATETIME
} df_type;

/* A date and a date with a time. Both have no time zone. A column of them is
 * read with df_col(df, "name", df_date). Use df_push_null for a null: DF_NULL
 * does not fit in a struct. */
typedef struct { int32_t days; } df_date;       /* days since 1970-01-01, 4 bytes */
typedef struct { int64_t us; } df_datetime;     /* microseconds since 1970, 8 bytes */

/* The strictest basic alignment. MSVC has no max_align_t in C. */
typedef union {
    long long   i;
    long double f;
    void       *p;
    void      (*fn)(void);
} df__max_align;

/* The hidden header in front of element 0 of every column. Use the macros in
 * "Read a column" instead of these fields. */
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
    bool     is_uns;
    bool     in_frame;
    df_type  type;
    uint8_t  time_kind; /* 0: a number; 1: a date (days); 2: a date and time (microseconds) */
    void    *pending;   /* df_set: the string that the new value replaces */
    size_t   pending_row; /* df_set: the row, so the macro evaluates it once */
    alignas(df__max_align) char data[];
} df_col_hdr;

/* ==================== Errors ==================== */

/* Why the latest failure in this thread happened. A later success does not
 * clear it, so read it only after a function reports a failure. */
DF_API const char *df_error(void);

/* Why df failed first: the message df_error had then. It stays with df, so later
 * calls do not replace it. Empty if df has not failed. For NULL, it is df_error. */
DF_API const char *df_error_of(const df_t *df);

/* False if df is NULL, or if any change to it has failed. The mark never
 * clears, so you can run several steps and check once at the end. */
DF_API bool   df_ok(const df_t *df);

/* Mark df as failed, with your message for df_error. For your own functions that
 * check their input, so that one df_ok covers them too. df may be NULL: then only
 * df_error changes. */
DF_API void   df_set_failed(df_t *df, const char *message);

/* ==================== Threads ==================== */

/* Define DF_THREADS before the include to let Parquet reading and sorting use
 * several threads (add -pthread with GCC or Clang on Linux). Your DF_MALLOC
 * functions, if you replace them, must then be safe to call from any thread.
 * Without DF_THREADS these do nothing, and df_threads returns 1. */
DF_API void   df_set_threads(int n);   /* 0, the default: one thread for each core */
DF_API int    df_threads(void);        /* the number that will be used */

/* ==================== Make and free ==================== */

DF_API df_t  *df_new(void);
DF_API void   df_free(df_t *df);          /* frees the columns too; NULL is fine */

/* A copy that you free and can change on its own. NULL on failure. It shares the
 * text of its strings with the original, which uses little memory. */
DF_API df_t  *df_clone(const df_t *df);

/* A new column from a list of values; DF_NULL marks a missing one. NULL on
 * failure. Pass it to df_from or df_add, or free it with df_col_free. */
#define df_series(name, T, ...) \
    ((T *)df__make_series((name), DF__STR(__VA_ARGS__), (const T[]){ __VA_ARGS__ }, \
                    sizeof((const T[]){ __VA_ARGS__ }) / sizeof(T), sizeof(T), \
                    df__type(*(const T *)0), df__is_str(*(const T *)0), df__is_flt(*(const T *)0), \
                    df__is_uns(*(const T *)0)))

/* A dataframe from named columns, which it then owns. NULL on failure, and the
 * columns are freed then. */
#define df_from(...) \
    df__from_cols((void *const[]){ __VA_ARGS__ }, \
                  sizeof((void *const[]){ __VA_ARGS__ }) / sizeof(void *))

#define DF_NULL 00000000   /* write it as the whole value, never inside an expression */

/* Add a value to a column that no dataframe owns; start with a NULL pointer.
 * False if memory runs out. The column can move, and `a` is evaluated more than
 * once: pass a plain variable. A wrong type or an owned column calls DF_ASSERT. */
#define df_push(a, val) \
    df__ok(df__col_prepare(&(a), sizeof(*(a)), df__type(*(a)), df__is_flt(*(a)), df__is_uns(*(a))) \
        ? ((a)[df__hdr(a)->len] = (val), df__col_commit((a), df__is_str(*(a)), DF__STR(val))) \
        : false)

#define df_push_null(a) \
    df__col_push_null_ptr(&(a), sizeof(*(a)), df__type(*(a)), df__is_flt(*(a)), df__is_uns(*(a)))

/* Free a column that no dataframe owns, and set the pointer to NULL. */
#define df_col_free(a) df__col_release(&(a))

/* ==================== Conditions ==================== */

/* A filter written as data, so that a reader can use it while it reads. A null
 * (or NaN) passes no condition. A date column compares in seconds. */
typedef enum { DF_EQ, DF_NE, DF_LT, DF_LE, DF_GT, DF_GE } df_cmp;

typedef struct {
    const char *col;
    df_cmp      cmp;
    double      value;     /* for a number column */
    const char *text;      /* for a string column, else NULL */
    uint8_t     kind;      /* a date column: 1; a datetime column: 2; else 0 */
    int64_t     when;      /* for a date or datetime column: days or microseconds */
} df_cond;

#define df_when(col, cmp, value)     ((df_cond){ (col), (cmp), (value), NULL, 0, 0 })
#define df_when_text(col, cmp, text) ((df_cond){ (col), (cmp), 0, (text), 0, 0 })
/* For a date or a datetime column. A null passes no condition. */
#define df_when_date(col, cmp, date)     df__when_time((col), (cmp), 1, (date).days)
#define df_when_datetime(col, cmp, time) df__when_time((col), (cmp), 2, (time).us)
static inline df_cond df__when_time(const char *col, df_cmp cmp, uint8_t kind, int64_t when)
{
    return (df_cond){ col, cmp, (double)when, NULL, kind, when };
}
/* All conditions must hold. */
#define DF_WHERE(...) ((const df_cond[]){ __VA_ARGS__, { NULL, DF_EQ, 0, NULL, 0, 0 } })

/* ==================== Files ==================== */

/* Every reader returns a new dataframe that you free, or NULL on failure. */

/* Read a CSV or Parquet file. The first bytes of the file decide. */
DF_API df_t  *df_read(const char *path);

/* CSV: a column becomes int64_t, double, bool or char *, from all of its values.
 * It is bool only if every value is true or false. The path versions need a regular file; use the _mem versions for other input. */
typedef enum {
    DF_CSV_AUTO, DF_CSV_INT, DF_CSV_FLOAT, DF_CSV_STRING,
    DF_CSV_BOOL, DF_CSV_DATE, DF_CSV_DATETIME,
    /* Smaller columns, to save memory: int8_t, int16_t, int32_t and float. A
     * whole number that does not fit makes the read fail. */
    DF_CSV_INT8, DF_CSV_INT16, DF_CSV_INT32, DF_CSV_FLOAT32
} df_csv_type;

typedef struct {
    const char *col;
    df_csv_type type;
} df_csv_col_type;

/* Every field is optional: zero means the default. */
typedef struct {
    char                   delim;        /* default ',' */
    size_t                 skip_rows;    /* lines before the header */
    size_t                 max_rows;     /* 0 reads all rows */
    const char *const     *usecols;      /* DF_COLS(...) */
    const df_csv_col_type *types;        /* DF_TYPES(...) */
    const char *const     *na_values;    /* DF_COLS(...): replaces the default words */
    bool                   skip_space;   /* ignore spaces before a field */
    bool                   infer_quoted; /* find number types in quoted fields too */
    bool                   drop_fraction;/* drop fractional digits beyond 6 decimals */
    const df_cond         *where;        /* DF_WHERE(...): keep only rows that pass */
    bool                   bad_as_null;  /* a value that does not fit its given type is null */
} df_csv_opts;

/* Lists for the options and for the multi-column functions. */
#define DF_COLS(...)  ((const char *const[]){ __VA_ARGS__, NULL })
#define DF_TYPES(...) ((const df_csv_col_type[]){ __VA_ARGS__, { NULL, DF_CSV_AUTO } })

DF_API df_t  *df_read_csv(const char *path);
DF_API df_t  *df_read_csv_mem(const char *buf, size_t len);
DF_API df_t  *df__read_csv_opts(const char *path, df_csv_opts opts);
DF_API df_t  *df__read_csv_mem_opts(const char *buf, size_t len, df_csv_opts opts);
/* With options. Name the ones you need: df_read_csv_opts(path, .delim = ';'). The
 * macros need at least one option; with none, call df_read_csv or df_read_csv_mem. */
#define df_read_csv_opts(path, ...) \
    df__read_csv_opts((path), (df_csv_opts){ __VA_ARGS__ })
#define df_read_csv_mem_opts(buf, len, ...) \
    df__read_csv_mem_opts((buf), (len), (df_csv_opts){ __VA_ARGS__ })

/* False on failure; the file can then be incomplete. */
DF_API bool   df_write_csv(const df_t *df, const char *path);

typedef enum {
    DF_QUOTE_TYPED,       /* also quote text that would read back as a number or null */
    DF_QUOTE_NEEDED,      /* only text with the delimiter, a quote or a line break */
    DF_QUOTE_ALL          /* every string */
} df_quote;

/* Every field is optional. A file written with decimals or separators does not
 * read back as the same values. */
typedef struct {
    char     delim;           /* default ',' */
    int      float_decimals;  /* 0: exact; n: that many places; -1: whole numbers */
    char     thousands_sep;   /* such as ',': groups the digits of float columns */
    df_quote quote;
    const char *const *group_cols;  /* DF_COLS(...): group exactly these columns,
                                     * integers too, instead of the float ones */
} df_write_opts;

DF_API bool   df__write_csv_opts(const df_t *df, const char *path, df_write_opts opts);
#define df_write_csv_opts(df, path, ...) \
    df__write_csv_opts((df), (path), (df_write_opts){ __VA_ARGS__ })

/* Parquet: flat columns, uncompressed or Snappy (not Zstd, which polars writes
 * by default). Columns keep their width: read an int32 column as int32_t. */
typedef struct {
    const char *const *usecols;   /* DF_COLS(...) */
    size_t             max_rows;  /* 0 reads all rows */
    const df_cond     *where;     /* DF_WHERE(...): blocks that cannot match are skipped */
} df_parquet_opts;

DF_API df_t  *df_read_parquet(const char *path);
DF_API df_t  *df__read_parquet_opts(const char *path, df_parquet_opts opts);
#define df_read_parquet_opts(path, ...) \
    df__read_parquet_opts((path), (df_parquet_opts){ __VA_ARGS__ })
DF_API df_t  *df_read_parquet_mem(const void *buf, size_t len, df_parquet_opts opts);

/* ---------- A file in parts ---------- */

/* For a file that should not be in memory all at once. Open it, take parts
 * until NULL, then check df_chunks_ok and close:
 *
 *     df_chunks *it = df_chunks_csv("huge.csv", (df_csv_opts){0}, 100000);
 *     for (df_t *part; (part = df_chunks_next(it)); df_free(part)) { ... }
 *     if (!df_chunks_ok(it)) puts(df_error());
 *     df_chunks_close(it);
 *
 * The condition columns must be among the loaded ones. max_rows counts the rows
 * read from the file, before "where". */
typedef struct df_chunks df_chunks;

/* rows is the size of a part; 0 means 65536. The file is first read once, to
 * give every part the same column types. Give the type of every loaded column in
 * opts.types to skip that first read, which makes it about twice as fast. NULL
 * on failure. */
DF_API df_chunks *df_chunks_csv(const char *path, df_csv_opts opts, size_t rows);
/* A part is one row group of the file. */
DF_API df_chunks *df_chunks_parquet(const char *path, df_parquet_opts opts);
DF_API df_t      *df_chunks_next(df_chunks *it);          /* yours to free */
DF_API bool       df_chunks_ok(const df_chunks *it);      /* false after a failure */
DF_API size_t     df_chunks_skipped(const df_chunks *it); /* Parquet blocks not read */
DF_API void       df_chunks_close(df_chunks *it);

/* ==================== Read a column ==================== */

/* These accept a NULL column. */
#define df_len(a)         ((a) ? df__hdr(a)->len : 0)
#define df_cap(a)         ((a) ? df__hdr(a)->cap : 0)
#define df_null_count(a)  ((a) ? df__hdr(a)->null_count : 0)
#define df_col_name(a)    ((a) ? df__hdr(a)->name : NULL)
/* Does not check that i < df_len(a). A null row reads as 0 or NULL. */
#define df_is_null(a, i)  ((a) && df__hdr(a)->valid && !df__hdr(a)->valid[(i)])

DF_API size_t df_nrows(const df_t *df);

/* The column as a plain array of T, still owned by df. NULL if there is no such
 * column or it does not hold T, so check it before use. */
#define df_col(df, name, T) \
    ((T *)df__col_find((df), (name), df__type(*(T *)0), sizeof(T)))
/* df_col, and mark df as failed if the column is missing or has another type.
 * df_derive does nothing on a failed df, so fetch every column with this, then
 * derive, then check df_ok once. */
#define df_require_col(df, name, T) \
    ((T *)df__col_require((df), (name), df__type(*(T *)0), sizeof(T)))
#define df_col_at(df, idx, T) \
    ((T *)df__col_at((df), (idx), df__type(*(T *)0), sizeof(T)))

/* Print the first max_rows rows; 0 prints all of them. */
DF_API void   df_print(const df_t *df, size_t max_rows);

typedef struct {
    size_t max_rows;        /* 0 prints all */
    int    float_decimals;  /* 0: the usual two; n: that many places; -1: whole numbers */
    char   thousands_sep;   /* such as ',': groups the digits of float columns */
    const char *const *group_cols;  /* DF_COLS(...): group exactly these instead */
} df_print_opts;

DF_API void   df__print_with(const df_t *df, df_print_opts opts);
#define df_print_with(df, ...) \
    df__print_with((df), (df_print_opts){ __VA_ARGS__ })

/* The element type of the column at idx, or DF_T_OTHER if there is none. A date
 * column is DF_T_DATE, and a datetime column is DF_T_DATETIME. Compare 64-bit columns with these two names: int64_t is
 * "long" on one system and "long long" on another. */
DF_API df_type df_col_type(const df_t *df, size_t idx);
#define DF_T_INT64  df__type((int64_t)0)
#define DF_T_UINT64 df__type((uint64_t)0)

/* ==================== Change values ==================== */

/* Change one row that exists, also in a dataframe. DF_NULL makes it null; any
 * other value clears the null. Use this, not "=", for a string or a null row.
 * False if the row is past the end or the type is wrong. */
#define df_set(col, row, val) \
    df__ok(df__set_begin((col), (row), sizeof(*(col)), df__type(*(col)), DF__STR(val)) \
        ? (*df__typed_slot(col, df__set_slot(), df__set_row()) = (val), \
           df__set_commit_cur(df__is_str(*(col)), DF__STR(val))) \
        : false)

DF_API bool   df_set_null(void *col, size_t row);

/* Replace every null in a column. DF_NULL is not allowed as the value. */
#define df_fill_null(col, val) \
    df__ok(df__fill_begin((col), sizeof(*(col)), df__type(*(col)), DF__STR(val)) \
        ? (*df__typed_slot(col, df__fill_slot(), df__fill_row()) = (val), \
           df__fill_commit_cur(DF__STR(val))) \
        : df__fill_done())

/* Change a string column in place. ASCII only. */
DF_API bool   df_str_trim(void *col);
DF_API bool   df_str_lower(void *col);
DF_API bool   df_str_upper(void *col);

/* ==================== Rows ==================== */

/* These change df in place. On failure they return false and df_ok(df) becomes
 * false. */

/* Keep the rows where expr is true; i is the row number. Column pointers stay
 * valid. A null reads as 0, so test df_is_null in expr. Check df_ok after. */
#define df_filter(df, i, expr) \
    do { \
        df_t *_df_d = (df); /* before i exists: df may name a variable i */ \
        size_t *_df_keep = NULL; \
        bool _df_ok = df_ok(_df_d); \
        size_t _df_n = df_nrows(_df_d); \
        for (size_t i = 0; _df_ok && i < _df_n; i++) { \
            if (expr) _df_ok = df_push(_df_keep, i); \
        } \
        if (_df_ok) df__keep_rows(_df_d, _df_keep, df_len(_df_keep)); \
        else df__fail(_df_d); \
        df_col_free(_df_keep); \
    } while (0)

DF_API bool   df_slice(df_t *df, size_t offset, size_t count);
DF_API bool   df_head(df_t *df, size_t n);
DF_API bool   df_tail(df_t *df, size_t n);

typedef enum {
    DF_ASC  = 0,
    DF_DESC = 1
} df_order;

typedef struct {
    const char *col;
    df_order    order;
} df_sort_key;

/* Sorting keeps the order of equal rows and puts nulls last. No row moves if it
 * fails. */
DF_API bool   df_sort(df_t *df, const char *col_name, df_order order);

/* Keep the n rows with the smallest (DF_ASC) or largest (DF_DESC) values, in
 * that order. The result is the same as df_sort then df_head, without sorting
 * every row. */
DF_API bool   df_top(df_t *df, const char *col_name, size_t n, df_order order);

/* Add the rows of `more` below the rows of df. Columns are matched by name; both
 * must have the same names and types. An empty df (from df_new) takes them all.
 * No row is added if it fails. */
DF_API bool   df_append(df_t *df, const df_t *more);

#define df_asc(col)  ((df_sort_key){ (col), DF_ASC })
#define df_desc(col) ((df_sort_key){ (col), DF_DESC })

/* Sort by several columns. The first key is the most important. */
#define df_sort_by(df, ...) \
    df__sort_by((df), (const df_sort_key[]){ __VA_ARGS__ }, \
                sizeof((const df_sort_key[]){ __VA_ARGS__ }) / sizeof(df_sort_key))

DF_API bool   df_drop_any_null(df_t *df);
#define df_drop_nulls(df, ...) \
    df__drop_nulls((df), (const char *const[]){ __VA_ARGS__ }, \
                   sizeof((const char *const[]){ __VA_ARGS__ }) / sizeof(const char *))

/* Free the memory that removed rows left behind. This moves the columns: get
 * your column pointers again with df_col. A failure loses nothing and does not
 * change df_ok. */
DF_API bool   df_shrink(df_t *df);

/* ==================== Columns ==================== */

/* These change df in place. On failure they return false and df_ok(df) becomes
 * false. A name can be used once. */

/* Move a column into df under this name. A column you built with df_push has no
 * name until you do this. df then owns it: do not push to it or free it. On
 * failure it is still yours. */
#define df_add(df, name, col) \
    df__add_col((df), (name), df__col_arg(col), df__is_void(col) ? 0 : sizeof(df__elem(col)), \
                df__type(df__elem(col)))

/* df_series and df_add in one step. */
#define df_add_series(df, name, T, ...) \
    df__add_series((df), df_series((name), T, __VA_ARGS__))

/* Add a column computed row by row; i is the row number. Check df_ok after.
 * df_derive_where makes the row null where cond is false. */
#define df_derive_where(df, name, T, i, cond, expr) \
    do { \
        df_t *_df_d = (df); \
        bool _df_ok = df_ok(_df_d);   /* after a failure, expr is never evaluated */ \
        size_t _df_n = df_nrows(_df_d); \
        T *_df_new = _df_ok ? (T *)df__col_reserve(_df_n, sizeof(T), df__type(*(T *)0)) : NULL; \
        _df_ok = _df_ok && (_df_n == 0 || _df_new != NULL); \
        for (size_t i = 0; _df_ok && i < _df_n; i++) \
            _df_ok = (cond) ? df_push(_df_new, (expr)) : df_push_null(_df_new); \
        if (_df_ok) _df_ok = df_add(_df_d, (name), _df_new); \
        else df__fail(_df_d); \
        if (!_df_ok) df_col_free(_df_new); \
    } while (0)

#define df_derive(df, name, T, i, expr) df_derive_where(df, name, T, i, true, expr)

/* A new text column made with a printf format, for example
 * df_derive_format(df, "label", i, "%d-%s", year[i], code[i]). Any length fits.
 * A null number reads as 0 and a null string as NULL: use the _where form. */
#define df_derive_format_where(df, name, i, cond, ...) \
    do { \
        df_t *_df_d = (df); \
        df__text _df_text = { NULL, 0 }; \
        bool _df_ok = df_ok(_df_d); \
        size_t _df_n = df_nrows(_df_d); \
        char **_df_new = _df_ok \
            ? (char **)df__col_reserve(_df_n, sizeof(char *), DF_T_STR) : NULL; \
        _df_ok = _df_ok && (_df_n == 0 || _df_new != NULL); \
        for (size_t i = 0; _df_ok && i < _df_n; i++) { \
            if (cond) \
                _df_ok = df__format(&_df_text, __VA_ARGS__) && df_push(_df_new, _df_text.p); \
            else \
                _df_ok = df_push_null(_df_new); \
        } \
        if (_df_ok) _df_ok = df_add(_df_d, (name), _df_new); \
        else df__fail(_df_d); \
        if (!_df_ok) df_col_free(_df_new); \
        df__text_free(&_df_text); \
    } while (0)

#define df_derive_format(df, name, i, ...) \
    df_derive_format_where(df, name, i, true, __VA_ARGS__)

/* Keep only these columns, in this order, or remove these columns. */
#define df_select(df, ...) \
    df__select((df), (const char *const[]){ __VA_ARGS__ }, \
               sizeof((const char *const[]){ __VA_ARGS__ }) / sizeof(const char *))

#define df_drop(df, ...) \
    df__drop((df), (const char *const[]){ __VA_ARGS__ }, \
             sizeof((const char *const[]){ __VA_ARGS__ }) / sizeof(const char *))

DF_API bool   df_rename(df_t *df, const char *old_name, const char *new_name);

/* Put a new column in the place of an existing one, which is freed. Its type can
 * differ. df then owns col; on failure it is still yours. */
#define df_replace(df, name, col) \
    df__replace_col((df), (name), df__col_arg(col), df__is_void(col) ? 0 : sizeof(df__elem(col)), \
                    df__type(df__elem(col)))

/* df_derive onto an existing column. expr can read the old values; your pointer
 * to the old column is invalid afterwards. */
#define df_derive_replace_where(df, name, T, i, cond, expr) \
    do { \
        df_t *_df_d = (df); \
        bool _df_ok = df_ok(_df_d); \
        size_t _df_n = df_nrows(_df_d); \
        T *_df_new = _df_ok ? (T *)df__col_reserve(_df_n, sizeof(T), df__type(*(T *)0)) : NULL; \
        _df_ok = _df_ok && (_df_n == 0 || _df_new != NULL); \
        for (size_t i = 0; _df_ok && i < _df_n; i++) \
            _df_ok = (cond) ? df_push(_df_new, (expr)) : df_push_null(_df_new); \
        if (_df_ok) _df_ok = df_replace(_df_d, (name), _df_new); \
        else df__fail(_df_d); \
        if (!_df_ok) df_col_free(_df_new); \
    } while (0)

#define df_derive_replace(df, name, T, i, expr) \
    df_derive_replace_where(df, name, T, i, true, expr)

/* Where `target` is null, take the value of `source` in the same row. The types
 * must be equal, or target a float column and source numeric. */
DF_API bool   df_fill_null_from(df_t *df, const char *target, const char *source);

/* Round every float and double column to this many decimals; halves go away
 * from zero. */
DF_API bool   df_round(df_t *df, int decimals);

/* ==================== Statistics ==================== */

/* A number that is exact: a whole number from an integer or date column, a
 * double from any other number column, or null when there is none. */
typedef enum { DF_VAL_NULL, DF_VAL_INT, DF_VAL_FLOAT } df_val_type;

typedef struct {
    df_val_type type;
    union {
        int64_t i;
        double  f;
    };
} df_val;

static inline bool df_val_is_null(df_val v) { return v.type == DF_VAL_NULL; }

/* As a double: a whole number rounds above 2^53, and null is NaN. */
static inline double df_val_f64(df_val v)
{
    return v.type == DF_VAL_FLOAT ? v.f : v.type == DF_VAL_INT ? (double)v.i : (double)NAN;
}

/* As an int64_t: a double is cut at the point, and one out of range or null is 0. */
static inline int64_t df_val_i64(df_val v)
{
    if (v.type == DF_VAL_INT)
        return v.i;
    return v.type == DF_VAL_FLOAT && v.f > -9.2e18 && v.f < 9.2e18 ? (int64_t)v.f : 0;
}

/* These give DF_VAL_FLOAT, or null for a column that is not numeric or has no
 * value. Nulls and NaN are skipped. */
DF_API df_val df_col_mean(const void *col);
DF_API df_val df_col_std(const void *col);       /* sample: divides by n - 1 */
DF_API df_val df_col_median(const void *col);

/* The number of different values that are not null. 0 on failure. Unlike
 * n_unique in Polars, null is not a value: add 1 if df_null_count(col) > 0 to
 * get the Polars number. df_nunique counts the same way. */
DF_API size_t df_col_nunique(const void *col);
DF_API df_val df_col_quantile(const void *col, double q);   /* q from 0 to 1 */

/* The sum, minimum and maximum of a column. Nulls and NaN are skipped.
 * An integer or date column gives DF_VAL_INT, exact; any other number column
 * gives DF_VAL_FLOAT. The result is null for a column that is not numeric, and
 * for min and max when there is no value. The sum of no values is 0. If the
 * exact sum does not fit int64_t, or an unsigned value is above INT64_MAX, the
 * result is null and df_error says why. */
DF_API df_val df_col_sum(const void *col);
DF_API df_val df_col_min(const void *col);
DF_API df_val df_col_max(const void *col);

DF_API void   df_describe(const df_t *df);

/* ==================== Group and join ==================== */

typedef enum {
    DF_AGG_COUNT,
    DF_AGG_SUM,
    DF_AGG_MEAN,
    DF_AGG_MIN,
    DF_AGG_MAX,
    DF__AGG_SUM_INT,    /* private: df_sum, df_min and df_max pick these for integers */
    DF__AGG_MIN_INT,
    DF__AGG_MAX_INT,
    DF_AGG_MEDIAN,
    DF_AGG_NUNIQUE
} df_agg_op;

typedef struct {
    const char *col;
    df_agg_op   op;
    const char *alias;    /* the name of the result column */
} df_agg;

/* df_count counts rows; df_count_col counts the values that are not null. df_sum,
 * df_min and df_max give an exact int64_t for an integer or date column and a
 * double for a float column. */
#define df_count(alias)          ((df_agg){ NULL,  DF_AGG_COUNT,   (alias) })
#define df_count_col(col, alias) ((df_agg){ (col), DF_AGG_COUNT,   (alias) })
#define df_sum(col, alias)       ((df_agg){ (col), DF_AGG_SUM,     (alias) })
#define df_mean(col, alias)      ((df_agg){ (col), DF_AGG_MEAN,    (alias) })
#define df_min(col, alias)       ((df_agg){ (col), DF_AGG_MIN,     (alias) })
#define df_max(col, alias)       ((df_agg){ (col), DF_AGG_MAX,     (alias) })
#define df_median(col, alias)    ((df_agg){ (col), DF_AGG_MEDIAN,  (alias) })
/* The number of different values that are not null. For the share of rows that
 * pass a test, take df_mean of a bool column: the result is from 0 to 1. */
#define df_nunique(col, alias)   ((df_agg){ (col), DF_AGG_NUNIQUE, (alias) })

/* Group by one or more columns into a new dataframe that you free; df does not
 * change. NULL on failure. Groups keep the order of first appearance, and null
 * keys form a group. */
#define df_summarize(df, keys, ...) \
    df__summarize((df), (keys), (const df_agg[]){ __VA_ARGS__ }, \
                  sizeof((const df_agg[]){ __VA_ARGS__ }) / sizeof(df_agg))

/* The same with one key, but it REPLACES df with the result: the old columns
 * and your pointers to them are gone. */
#define df_groupby(df, key_col, ...) \
    df__groupby((df), (key_col), (const df_agg[]){ __VA_ARGS__ }, \
                sizeof((const df_agg[]){ __VA_ARGS__ }) / sizeof(df_agg))

typedef enum {
    DF_JOIN_INNER = 0,   /* rows that match */
    DF_JOIN_LEFT  = 1,   /* every left row; in left order */
    DF_JOIN_RIGHT = 2,   /* every right row; in right order */
    DF_JOIN_OUTER = 3,   /* a left join, then the right rows that matched nothing */
    DF_JOIN_SEMI  = 4,   /* left rows that have a match; left columns only */
    DF_JOIN_ANTI  = 5    /* left rows that have no match; left columns only */
} df_join_how;

/* A new dataframe that you free; NULL on failure. Null keys never match. The
 * columns are the left ones, then the right ones that are not keys; a right
 * column with a taken name gets "_right". In a right or outer join, a row with
 * no left side takes its key from the right. */
DF_API df_t  *df_join(const df_t *left, const df_t *right,
                      const char *key_col, df_join_how how);
#define df_join_on(left, right, keys, how) df__join_on((left), (right), (keys), (how))

/* ==================== Window functions ==================== */

/* One result for each row, from the rows of its group in their current order:
 * sort first to choose the order. */
typedef enum {
    DF_WIN_SUM, DF_WIN_MIN, DF_WIN_MAX,
    DF_WIN_ROW_NUMBER, DF_WIN_RANK, DF_WIN_LAG, DF_WIN_LEAD,
    DF_WIN_ROLLING_SUM, DF_WIN_ROLLING_MEAN,
    DF_WIN_GROUP_SUM, DF_WIN_GROUP_MEAN, DF_WIN_GROUP_MIN, DF_WIN_GROUP_MAX
} df_window_op;

typedef struct {
    df_window_op op;
    const char  *col;
    size_t       n;       /* rows back, rows ahead, or the window size */
    df_order     order;   /* for the rank */
} df_window_spec;

#define df_cumsum(col)         ((df_window_spec){ DF_WIN_SUM, (col), 0, DF_ASC })
#define df_cummin(col)         ((df_window_spec){ DF_WIN_MIN, (col), 0, DF_ASC })
#define df_cummax(col)         ((df_window_spec){ DF_WIN_MAX, (col), 0, DF_ASC })
#define df_row_number()        ((df_window_spec){ DF_WIN_ROW_NUMBER, NULL, 0, DF_ASC })
#define df_rank(col, order)    ((df_window_spec){ DF_WIN_RANK, (col), 0, (order) })
#define df_lag(col, k)         ((df_window_spec){ DF_WIN_LAG, (col), (k), DF_ASC })
#define df_lead(col, k)        ((df_window_spec){ DF_WIN_LEAD, (col), (k), DF_ASC })
#define df_rolling_sum(col, w) ((df_window_spec){ DF_WIN_ROLLING_SUM, (col), (w), DF_ASC })
#define df_rolling_mean(col, w) ((df_window_spec){ DF_WIN_ROLLING_MEAN, (col), (w), DF_ASC })
/* One value for the whole group, put on every row of it (also on null rows). */
#define df_group_sum(col)      ((df_window_spec){ DF_WIN_GROUP_SUM, (col), 0, DF_ASC })
#define df_group_mean(col)     ((df_window_spec){ DF_WIN_GROUP_MEAN, (col), 0, DF_ASC })
#define df_group_min(col)      ((df_window_spec){ DF_WIN_GROUP_MIN, (col), 0, DF_ASC })
#define df_group_max(col)      ((df_window_spec){ DF_WIN_GROUP_MAX, (col), 0, DF_ASC })

/* Add the column `name`. `by` lists the group columns with DF_COLS, or is NULL
 * for one group. Nulls and NaN give null and are not counted. False on failure. */
DF_API bool   df_window(df_t *df, const char *name, df_window_spec spec, const char *const *by);

/* ==================== Dates ==================== */

/* df_date and df_datetime are declared near the top. A date has a day count and
 * no time of day. A datetime keeps microseconds. Neither has a time zone.
 * CFrames never guesses that a column is a date: ask for it in the CSV types. */

/* Build a date. The day is not checked: df_date_ymd(2021, 2, 30) is 2021-03-02. */
DF_API df_date     df_date_ymd(int year, int month, int day);
DF_API df_datetime df_datetime_ymd_hms(int year, int month, int day, int hour, int minute,
                                       int second);

/* "YYYY-MM-DD[ HH:MM[:SS[.ffffff]]][Z or +HH:MM]". A zone converts to UTC. A date
 * takes no time of day. False if the text is not a date: nothing is written. */
DF_API bool        df_parse_date(const char *s, df_date *out);
DF_API bool        df_parse_datetime(const char *s, df_datetime *out);

/* Seconds since 1970, for a column of Unix times. A datetime rounds down. */
DF_API df_date     df_date_from_unix(int64_t secs);
DF_API int64_t     df_date_unix(df_date d);
DF_API df_datetime df_datetime_from_unix(int64_t secs);
DF_API int64_t     df_datetime_unix(df_datetime t);

/* Parts of a date or a datetime: df_year(d[i]). Weekday: Monday is 0, Sunday is 6.
 * Hour, minute, second and microsecond need a datetime. */
#define df_year(x)        _Generic((x), df_date: df__date_year, df_datetime: df__time_year)(x)
#define df_month(x)       _Generic((x), df_date: df__date_month, df_datetime: df__time_month)(x)
#define df_day(x)         _Generic((x), df_date: df__date_day, df_datetime: df__time_day)(x)
#define df_weekday(x)     _Generic((x), df_date: df__date_weekday, df_datetime: df__time_weekday)(x)
#define df_hour(t)        df__time_hour(t)
#define df_minute(t)      df__time_minute(t)
#define df_second(t)      df__time_second(t)
#define df_microsecond(t) df__time_micro(t)

/* ============================================================================
 *  Private. Nothing below is part of the API; it can change at any time.
 * ============================================================================ */

DF_API void   df__set_error(const char *fmt, ...);
DF_API void   df__clear_error(void);   /* not a failure, unlike df__set_error */
DF_API void   df__fail(df_t *df);
static inline bool df__ok(bool ok) { return ok; }

/* Types of values, found at compile time. */
#define df__hdr(a)        ((df_col_hdr *)((char *)(a) - offsetof(df_col_hdr, data)))

#define df__type(x) _Generic((x), \
    bool: DF_T_BOOL, char: DF_T_CHAR, signed char: DF_T_SCHAR, \
    unsigned char: DF_T_UCHAR, short: DF_T_SHORT, unsigned short: DF_T_USHORT, \
    int: DF_T_INT, unsigned int: DF_T_UINT, long: DF_T_LONG, \
    unsigned long: DF_T_ULONG, long long: DF_T_LLONG, \
    unsigned long long: DF_T_ULLONG, float: DF_T_FLOAT, double: DF_T_DOUBLE, \
    char *: DF_T_STR, const char *: DF_T_STR, \
    df_date: DF_T_DATE, df_datetime: DF_T_DATETIME, default: DF_T_OTHER)

#define df__is_flt(x)     _Generic((x), float: true, double: true, default: false)
#define df__is_str(x)     _Generic((x), char *: true, const char *: true, default: false)
#define df__is_uns(x)     _Generic((x), bool: true, char: ((char)-1 > 0), unsigned char: true, \
                                  unsigned short: true, unsigned int: true, \
                                  unsigned long: true, unsigned long long: true, default: false)

/* The value as text, after macro expansion, so DF_NULL can be recognised. */
#define DF__STR_I(...) #__VA_ARGS__
#define DF__STR(...)   DF__STR_I(__VA_ARGS__)

/* df_add accepts a typed column pointer or a void * one. */
typedef struct { char unused; } df__untyped;

#define df__elem(col)    (*_Generic((col), void *: (df__untyped *)0, \
                                    const void *: (df__untyped *)0, default: (col)))
#define df__is_void(col) _Generic((col), void *: true, const void *: true, default: false)
#define df__col_arg(col) _Generic((col), const void *: (void *)(col), default: (col))

/* Typed element pointer for df_set and df_fill_null; built-in types evaluate col once. */
#define df__typed_slot(col, slot, idx) \
    _Generic(*(col), \
        bool: (bool *)(slot), char: (char *)(slot), signed char: (signed char *)(slot), \
        unsigned char: (unsigned char *)(slot), short: (short *)(slot), \
        unsigned short: (unsigned short *)(slot), int: (int *)(slot), \
        unsigned int: (unsigned int *)(slot), long: (long *)(slot), \
        unsigned long: (unsigned long *)(slot), long long: (long long *)(slot), \
        unsigned long long: (unsigned long long *)(slot), float: (float *)(slot), \
        double: (double *)(slot), char *: (char **)(slot), \
        const char *: (const char **)(slot), default: (col) + (idx))

/* Columns */
DF_API void  *df__col_find(const df_t *df, const char *name, df_type type, size_t elem_size);
DF_API void  *df__col_at(const df_t *df, size_t idx, df_type type, size_t elem_size);
DF_API void  *df__col_grow(void *col, size_t needed, size_t elem_size);
DF_API void  *df__col_reserve(size_t n, size_t elem_size, df_type type);
DF_API void  *df__col_push_null(void *col, size_t elem_size);
DF_API char **df__col_push_str(char **col, const char *s);
DF_API bool   df__col_prepare(void *col_ptr, size_t elem_size, df_type type,
                              bool is_flt, bool is_uns);
DF_API bool   df__col_push_null_ptr(void *col_ptr, size_t elem_size, df_type type,
                                    bool is_flt, bool is_uns);
DF_API bool   df__col_commit(void *col, bool is_str, const char *val_text);
DF_API void   df__col_free(void *col);
DF_API void   df__col_release(void *col_ptr);
DF_API void  *df__make_series(const char *name, const char *vals_text, const void *vals,
                              size_t n, size_t esz, df_type type,
                              bool is_str, bool is_flt, bool is_uns);

/* Dataframes */
DF_API bool   df__add_col(df_t *df, const char *name, void *col, size_t elem_size, df_type type);
DF_API bool   df__add_series(df_t *df, void *col);
DF_API df_t  *df__from_cols(void *const *cols, size_t ncols);
DF_API void   df__keep_rows(df_t *df, const size_t *keep, size_t n_keep);
DF_API bool   df__select(df_t *df, const char *const *names, size_t nnames);
DF_API bool   df__drop(df_t *df, const char *const *names, size_t nnames);
DF_API bool   df__drop_nulls(df_t *df, const char *const *names, size_t nnames);
DF_API bool   df__sort_by(df_t *df, const df_sort_key *keys, size_t nkeys);

/* df_set and df_fill_null */
DF_API bool   df__set_begin(void *col, size_t row, size_t elem_size, df_type type,
                            const char *val_text);
DF_API void  *df__set_slot(void);
DF_API size_t df__set_row(void);
DF_API bool   df__set_commit_cur(bool is_str, const char *val_text);
DF_API bool   df__fill_begin(void *col, size_t elem_size, df_type type, const char *val_text);
DF_API void  *df__fill_slot(void);
DF_API size_t df__fill_row(void);
DF_API bool   df__fill_commit_cur(const char *val_text);
DF_API bool   df__fill_done(void);

/* Conditions */
DF_API bool   df__keep_where(df_t *df, const df_cond *where);

/* A growing buffer for df_derive_format */
typedef struct { char *p; size_t cap; } df__text;
#if defined(__GNUC__) || defined(__clang__)
__attribute__((format(printf, 2, 3)))
#endif
DF_API bool   df__format(df__text *t, const char *fmt, ...);
DF_API void   df__text_free(df__text *t);
DF_API void  *df__col_require(df_t *df, const char *name, df_type type, size_t elem_size);

/* Date parts, behind the generic macros above. */
DF_API int    df__date_year(df_date d);
DF_API int    df__date_month(df_date d);
DF_API int    df__date_day(df_date d);
DF_API int    df__date_weekday(df_date d);
DF_API int    df__time_year(df_datetime t);
DF_API int    df__time_month(df_datetime t);
DF_API int    df__time_day(df_datetime t);
DF_API int    df__time_weekday(df_datetime t);
DF_API int    df__time_hour(df_datetime t);
DF_API int    df__time_minute(df_datetime t);
DF_API int    df__time_second(df_datetime t);
DF_API int    df__time_micro(df_datetime t);

/* Replace a column */
DF_API bool   df__replace_col(df_t *df, const char *name, void *col,
                              size_t elem_size, df_type type);

/* Group and join */
DF_API bool   df__groupby(df_t *df, const char *key_col, const df_agg *aggs, size_t naggs);
DF_API df_t  *df__summarize(const df_t *df, const char *const *keys,
                            const df_agg *aggs, size_t naggs);
DF_API df_t  *df__join_on(const df_t *left, const df_t *right,
                          const char *const *keys, df_join_how how);

#endif /* DF_API_H */
