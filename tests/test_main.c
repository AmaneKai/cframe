#include <assert.h>
#include <float.h>
#include <locale.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(_MSC_VER)
#  include <io.h>
#  define dup    _dup
#  define dup2   _dup2
#  define fileno _fileno
#else
#  include <unistd.h>
int dup(int);                 /* POSIX; hidden by -std=c11 on some systems */
int dup2(int, int);
int fileno(FILE *);
#endif

static long fail_after = -1;

static long live_blocks = 0;

static int test_may_alloc(void)
{
    if (fail_after < 0) return 1;
    if (fail_after == 0) return 0;
    fail_after--;
    return 1;
}

static void *test_count(void *p) { if (p) live_blocks++; return p; }

static void *test_malloc(size_t n)            { return test_may_alloc() ? test_count(malloc(n)) : NULL; }
static void *test_calloc(size_t n, size_t sz) { return test_may_alloc() ? test_count(calloc(n, sz)) : NULL; }
static void *test_realloc(void *p, size_t n)
{
    if (!test_may_alloc()) return NULL;
    void *q = realloc(p, n);
    if (q && !p) live_blocks++;
    return q;
}
static void test_free(void *p) { if (p) live_blocks--; free(p); }

#define DF_MALLOC(sz)      test_malloc(sz)
#define DF_REALLOC(p, sz)  test_realloc((p), (sz))
#define DF_CALLOC(n, sz)   test_calloc((n), (sz))
#define DF_FREE(p)         test_free(p)
static int refused = 0;
#define DF_ASSERT(x)       ((x) ? (void)0 : (void)refused++)
#define DF_IMPLEMENTATION
#include "df.h"

/* The reader's condition check, run on a loaded table. */
#define keep_where(df, ...) df__keep_where((df), DF_WHERE(__VA_ARGS__))

#define CAPTURE_FILE "build_test_capture.txt"
static int capture_saved = -1;

/* Send stdout to a file until capture_end. */
static void capture_begin(void)
{
    fflush(stdout);
    capture_saved = dup(fileno(stdout));
    FILE *f = fopen(CAPTURE_FILE, "wb");
    assert(f && capture_saved >= 0);
    assert(dup2(fileno(f), fileno(stdout)) >= 0);
    fclose(f);
}

/* Restore stdout and return what was printed. */
static void capture_end(char *buf, size_t cap)
{
    fflush(stdout);
    assert(dup2(capture_saved, fileno(stdout)) >= 0);
    FILE *f = fopen(CAPTURE_FILE, "r");
    assert(f);
    size_t n = fread(buf, 1, cap - 1, f);
    buf[n] = '\0';
    fclose(f);
    remove(CAPTURE_FILE);
}

/* Capture df_print output into a buffer. */
static char *print_to_string(const df_t *df)
{
    static char buf[8192];
    capture_begin();
    df_print(df, 0);
    capture_end(buf, sizeof(buf));
    return buf;
}

static void test_basic(void)
{
    df_t *df = df_from(
        df_series("name",  char *,  "alice", "bob",   "charlie 東京", "diana"),
        df_series("age",   int64_t, 25,      DF_NULL, 19,             28),
        df_series("score", double,  95.50,   88.00,   91.25,          0.00)
    );

    assert(df_nrows(df) == 4);
    printf("--- Full DataFrame ---\n");
    df_print(df, 10);

    int64_t *age   = df_col(df, "age", int64_t);
    double  *score = df_col(df, "score", double);
    assert(df_is_null(age, 1));

    df_filter(df, i, !df_is_null(age, i) && score[i] > 90.0);

    assert(df_nrows(df) == 2);
    printf("\n--- Filtered (age != NULL && score > 90) ---\n");
    df_print(df, 10);

    df_free(df);
}

/* Bug: df_series turned the real value -2147483648 into a null.
 * Now no value is special: only df_set_null makes a null. */
static void test_set_null(void)
{
    int64_t *a = df_series("a", int64_t, -2147483648LL, INT64_MIN, 7);
    int32_t *b = df_series("b", int32_t, INT32_MIN, 3);
    assert(df_null_count(a) == 0 && df_null_count(b) == 0);
    assert(a[0] == -2147483648LL && a[1] == INT64_MIN && b[0] == INT32_MIN);

    assert(df_set_null(a, 1));
    assert(df_set_null(a, 1));             /* Twice is fine: still one null. */
    assert(df_is_null(a, 1) && df_null_count(a) == 1 && a[1] == 0);
    assert(!df_is_null(a, 0) && !df_is_null(a, 2));
    assert(!df_set_null(a, 3));            /* Past the end. */
    assert(!df_set_null(NULL, 0));

    /* A string column frees the string when the row becomes null. */
    char **f = df_series("f", char *, "x", "y", NULL);
    assert(df_null_count(f) == 1 && df_is_null(f, 2));
    assert(df_set_null(f, 1));
    assert(f[1] == NULL && df_null_count(f) == 2 && strcmp(f[0], "x") == 0);

    /* The flags allocation fails: the column does not change. */
    fail_after = 0;
    assert(!df_set_null(b, 0));
    fail_after = -1;
    assert(!df_is_null(b, 0) && b[0] == INT32_MIN);

    df_col_free(a); df_col_free(b); df_col_free(f);
}

/* Bug: df_print showed large unsigned values as negative numbers. */
static void test_print_unsigned(void)
{
    uint32_t *u32 = NULL;
    uint64_t *u64 = NULL;
    assert(df_push(u32, 4000000000u));
    assert(df_push(u64, 18446744073709551615ull));

    df_t *df = df_new();
    assert(df_add(df, "u32", u32));
    assert(df_add(df, "u64", u64));
    char *out = print_to_string(df);
    assert(strstr(out, "4000000000"));
    assert(strstr(out, "18446744073709551615"));
    assert(!strstr(out, "-294967296") && !strstr(out, "| -1 "));
    df_free(df);

    df_t *s = df_from(df_series("u", uint16_t, 65535));
    assert(strstr(print_to_string(s), "65535"));
    df_free(s);
}

/* Bug: df_print cut very large floating-point values. */
static void test_print_large_float(void)
{
    df_t *df = df_from(df_series("x", double, 1e100, -1.5e300, 12.345));
    char *out = print_to_string(df);
    assert(strstr(out, "1e+100"));
    assert(strstr(out, "-1.5e+300"));
    assert(strstr(out, "12.35") || strstr(out, "12.34"));
    df_free(df);
}

/* Bug: df_filter removed rows without an error when memory ran out. */
static void test_filter_out_of_memory(void)
{
    df_t *df = df_from(df_series("n", int64_t, 1, 2, 3, 4, 5));
    assert(df);

    fail_after = 0;
    df_filter(df, i, i % 2 == 0);
    fail_after = -1;

    /* The filter could not build its keep list, so the dataframe must not change. */
    assert(!df_ok(df));
    assert(df_nrows(df) == 5);

    /* A filter on an already-failed dataframe does nothing (safe after df_require_col). */
    df_filter(df, i, i % 2 == 0);
    assert(df_nrows(df) == 5);
    df_free(df);

    df = df_from(df_series("n", int64_t, 1, 2, 3, 4, 5));
    assert(df);
    df_filter(df, i, i % 2 == 0);
    assert(df_ok(df) && df_nrows(df) == 3);
    df_free(df);
}

/* Bug: df__make_series built a wrong column when memory ran out. */
static void test_series_out_of_memory(void)
{
    /* Fail at each allocation in turn. Each run must return NULL or a full column. */
    for (long k = 0; k < 12; k++) {
        fail_after = k;
        char **s = df_series("s", char *, "a", NULL, "b", "c");
        fail_after = -1;

        if (s) {
            assert(df_len(s) == 4 && df_null_count(s) == 1);
            assert(strcmp(s[0], "a") == 0 && strcmp(s[3], "c") == 0);
            df_col_free(s);
        }
    }
}

/* Bug: df_push_null kept a freed pointer when the null flags could not be allocated. */
static void test_push_null_out_of_memory(void)
{
    int64_t *col = NULL;
    for (int64_t v = 0; v < 16; v++)
        assert(df_push(col, v));
    assert(df_len(col) == df_cap(col));   /* The next push must move the block. */

    fail_after = 0;
    assert(!df_push_null(col));
    fail_after = -1;

    /* col must still be the old, valid column. */
    assert(df_len(col) == 16 && col[15] == 15);
    assert(df_push_null(col));
    assert(df_len(col) == 17 && df_is_null(col, 16) && df_null_count(col) == 1);
    df_col_free(col);
}

/* Bug: the old DF_NULL was the number INT32_MIN, so real data matched it.
 * Now CFrames finds the word DF_NULL in the macro argument text. */
typedef struct { float x, y, z; } Vec3;
#define TWO_VALUES 1, 2
#define MISSING DF_NULL
#define MY_SERIES(name, ...) df_series((name), int64_t, __VA_ARGS__)

static void test_df_null_text(void)
{
    int32_t *a = df_series("a", int32_t, 0, INT32_MIN, DF_NULL);
    assert(df_null_count(a) == 1 && df_is_null(a, 2));
    assert(a[0] == 0 && a[1] == INT32_MIN);

    uint8_t *u = df_series("u", uint8_t, 255, DF_NULL);
    int16_t *h = df_series("h", int16_t, DF_NULL, -5);
    assert(df_is_null(u, 1) && u[0] == 255);
    assert(df_is_null(h, 0) && h[1] == -5);

    /* Commas and quotes inside a string or char literal are not separators. */
    char **s = df_series("s", char *, "a, \"DF_NULL\", b", DF_NULL, "x,y", NULL);
    assert(df_len(s) == 4 && df_null_count(s) == 2);
    assert(strcmp(s[0], "a, \"DF_NULL\", b") == 0 && strcmp(s[2], "x,y") == 0);
    char *c = df_series("c", char, ',', DF_NULL, '"');
    assert(df_len(c) == 3 && df_is_null(c, 1) && c[2] == '"');

    /* A struct series writes {DF_NULL}. */
    Vec3 *v = df_series("v", Vec3, {1, 2, 3}, {DF_NULL}, {4, 5, 6});
    assert(df_len(v) == 3 && df_is_null(v, 1) && v[2].x == 4);

    /* A trailing comma adds no value. */
    int *t = df_series("t", int, 1, DF_NULL,);
    assert(t && df_len(t) == 2 && df_is_null(t, 1));

    /* A macro that expands to two values: the text is expanded too, so it works. */
    int *m = df_series("m", int, TWO_VALUES, DF_NULL);
    assert(m && df_len(m) == 3 && m[1] == 2 && df_is_null(m, 2));
    df_col_free(m);

    /* An alias, parentheses and a wrapper macro all still mean DF_NULL. */
    int64_t *w = MY_SERIES("w", 5, MISSING, (DF_NULL), 0, 00);
    assert(w && df_len(w) == 5 && df_null_count(w) == 2);
    assert(df_is_null(w, 1) && df_is_null(w, 2));
    assert(!df_is_null(w, 3) && !df_is_null(w, 4));     /* 0 and 00 are real zeros */
    df_col_free(w);

    int64_t *q = NULL;
    assert(df_push(q, MISSING) && df_push(q, (DF_NULL)) && df_push(q, 0));
    assert(df_null_count(q) == 2 && !df_is_null(q, 2));
    df_col_free(q);

    /* df_push and df_add_series also see the word DF_NULL. */
    int64_t *p = NULL;
    assert(df_push(p, 0) && df_push(p, DF_NULL) && df_push(p, 7));
    assert(!df_is_null(p, 0) && df_is_null(p, 1) && p[2] == 7);

    df_t *df = df_new();
    assert(df_add_series(df, "x", int64_t, DF_NULL, 0));
    assert(df_is_null(df_col(df, "x", int64_t), 0) && !df_is_null(df_col(df, "x", int64_t), 1));
    df_free(df);

    df_col_free(a); df_col_free(u); df_col_free(h); df_col_free(s);
    df_col_free(c); df_col_free(v); df_col_free(t); df_col_free(p);
    assert(live_blocks == 0);
}

/* One df_push for every type: strings are copied, and NULL makes a null. */
static void test_push_strings(void)
{
    char buf[8] = "temp";
    char **s = NULL;
    assert(df_push(s, "Kanto"));
    assert(df_push(s, buf));
    assert(df_push(s, NULL));
    strcpy(buf, "XXXX");                   /* The column holds its own copy. */

    assert(df_len(s) == 3 && df_null_count(s) == 1);
    assert(strcmp(s[0], "Kanto") == 0 && strcmp(s[1], "temp") == 0);
    assert(df_is_null(s, 2) && s[2] == NULL);
    assert(df_push_null(s) && df_null_count(s) == 2);

    /* The string copy fails: the column does not change. */
    fail_after = 0;
    assert(!df_push(s, "lost"));
    fail_after = -1;
    assert(df_len(s) == 4);

    df_col_free(s);
    assert(live_blocks == 0);

    /* Numbers are not changed by the string logic. */
    int64_t *n = NULL;
    assert(df_push(n, 0) && df_push(n, -1));
    assert(df_len(n) == 2 && df_null_count(n) == 0 && n[1] == -1);
    df_col_free(n);
    assert(live_blocks == 0);
}

/* df_add_series adds a column in one line and frees it on failure. */
static void test_add_series(void)
{
    df_t *df = df_new();
    assert(df_add_series(df, "region", char *, "Kanto", NULL, "Kyushu"));
    assert(df_add_series(df, "n", int64_t, 1, 2, 3));
    assert(df_nrows(df) == 3 && df->ncols == 2);
    assert(df_is_null(df_col(df, "region", char *), 1));

    /* Wrong length: the new column is freed, and the dataframe does not change. */
    long before = live_blocks;
    assert(!df_add_series(df, "short", int64_t, 1, 2));
    assert(live_blocks == before && df->ncols == 2);

    /* df_series runs out of memory: nothing is added. */
    fail_after = 0;
    assert(!df_add_series(df, "x", int64_t, 7, 8, 9));
    fail_after = -1;
    assert(df->ncols == 2 && live_blocks == before);

    df_free(df);
    assert(live_blocks == 0);
}

/* df_ok reports a failed operation, and the flag stays set. */
static void test_df_ok(void)
{
    assert(!df_ok(NULL));

    df_t *df = df_from(df_series("n", int64_t, 1, 2, 3));
    assert(df_ok(df));

    df_filter(df, i, i > 0);
    assert(df_ok(df) && df_nrows(df) == 2);

    /* A wrong length fails. */
    assert(!df_add_series(df, "bad", int64_t, 1, 2, 3));
    assert(!df_ok(df));
    df_free(df);

    /* A filter that runs out of memory fails, and the rows stay. */
    df = df_from(df_series("n", int64_t, 1, 2, 3));
    fail_after = 0;
    df_filter(df, i, i > 0);
    fail_after = -1;
    assert(!df_ok(df) && df_nrows(df) == 3);
    df_free(df);
    assert(live_blocks == 0);
}

/* df_shrink frees unused capacity and keeps the data. */
static void test_df_shrink(void)
{
    int64_t *n = NULL;
    char **s = NULL;
    for (int64_t v = 0; v < 100; v++) {
        assert(df_push(n, v));
        assert(df_push(s, v % 2 ? "odd" : "even"));
    }
    assert(df_push_null(n));
    assert(df_push(s, DF_NULL));

    df_t *df = df_new();
    assert(df_add(df, "n", n) && df_add(df, "s", s));
    df_filter(df, i, i % 10 == 0 || i == 100);
    assert(df_nrows(df) == 11);
    assert(df_cap(df_col(df, "n", int64_t)) > 11);

    assert(df_shrink(df));
    n = df_col(df, "n", int64_t);          /* The columns moved: get them again. */
    s = df_col(df, "s", char *);
    assert(df_cap(n) == 11 && df_cap(s) == 11);
    assert(n[5] == 50 && strcmp(s[5], "even") == 0);
    assert(df_is_null(n, 10) && df_is_null(s, 10) && df_null_count(n) == 1);

    /* A failed shrink keeps every column valid. */
    df_filter(df, i, i < 5);
    fail_after = 0;
    assert(!df_shrink(df));
    fail_after = -1;
    assert(df_len(df_col(df, "n", int64_t)) == 5);

    df_free(df);
    assert(live_blocks == 0);
}

/* A lookup with the wrong type returns NULL. */
static void test_col_types(void)
{
    df_t *df = df_new();
    double *none = NULL;
    assert(df_add(df, "empty", none));
    assert(df_col(df, "empty", double) && !df_col(df, "empty", int64_t));
    df_free(df);

    df = df_from(df_series("t", double, 1.5), df_series("s", char *, "a"));
    assert(df_col(df, "t", double) && df_col(df, "s", char *) && df_col(df, "s", const char *));
    assert(!df_col(df, "t", int64_t));     /* Same size, different type. */
    assert(!df_col(df, "t", float));
    assert(!df_col(df, "s", int64_t));
    assert(!df_col(df, "missing", double));
    assert(df_col_at(df, 0, double) && !df_col_at(df, 0, char *) && !df_col_at(df, 2, double));
    df_free(df);
    assert(live_blocks == 0);
}

/* Bug: a push with the wrong pointer type, or to a column in a dataframe,
 * corrupted memory. Now the push is refused. */
static void test_push_refused(void)
{
    double *d = NULL;
    for (int i = 0; i < 16; i++)
        assert(df_push(d, i));

    refused = 0;
    char *wrong = (char *)d;
    assert(!df_push(wrong, 1) && !df_push_null(wrong));
    assert(refused == 2 && wrong == (char *)d && df_len(d) == 16);

    df_t *df = df_new();
    assert(df_add(df, "d", d));
    double *view = df_col(df, "d", double);

    refused = 0;
    assert(!df_push(view, 1.0) && !df_push_null(view));
    assert(refused == 2 && view == d && df_nrows(df) == 16);

    /* The dataframe frees the column, so df_col_free leaves it alone. */
    refused = 0;
    long before = live_blocks;
    df_col_free(view);
    assert(refused == 1 && view == d && live_blocks == before);
    assert(df_col(df, "d", double)[15] == 15);

    /* A column has one owner. */
    df_t *other = df_new();
    assert(!df_add(other, "d", view) && !df_ok(other));
    df_free(other);
    df_free(df);

    /* df_from frees a column that appears twice only once. */
    int *c = df_series("c", int, 1, 2);
    assert(!df_from(c, c));
    assert(live_blocks == 0);
}

/* Bug: df_add refused a column that was held in a void * variable. */
static void test_add_void_pointer(void)
{
    void *ages = df_series("age", int64_t, 1, 2);
    df_t *df = df_new();
    assert(df_add(df, "age", ages));
    assert(df_col(df, "age", int64_t)[1] == 2);

    /* A NULL void * has no type. */
    void *none = NULL;
    assert(!df_add(df, "none", none) && df->ncols == 1);

    df_free(df);
    assert(live_blocks == 0);
}

/* Bug: a failed add or df_from leaked columns. */
static void test_failure_leaks(void)
{
    df_t *df = df_from(df_series("n", int64_t, 1, 2));
    long before = live_blocks;
    double *none = NULL;
    assert(!df_add(df, "x", none));        /* Wrong length. */
    assert(live_blocks == before);
    df_free(df);

    int *a = df_series("a", int, 1);
    int *b = df_series("b", int, 2);
    fail_after = 0;                        /* df_new fails inside df_from. */
    assert(!df_from(a, b, a));
    fail_after = -1;
    assert(live_blocks == 0);
}

/* Bug: df_col_free used its argument several times. */
static void test_col_free_once(void)
{
    int *v[2] = { df_series("a", int, 1), df_series("b", int, 2) };
    int n = 2;
    df_col_free(v[--n]);
    assert(n == 1 && !v[1] && v[0] && v[0][0] == 1);
    df_col_free(v[--n]);
    assert(n == 0 && !v[0] && live_blocks == 0);
}

/* Bug: df_add refused a const void * column, and a column of only
 * pushed nulls did not count as a string column. */
static void test_const_void_and_null_strings(void)
{
    const void *c = df_series("c", int, 1);
    char **s = NULL;
    assert(df_push_null(s));

    df_t *df = df_new();
    assert(df_add(df, "c", c) && df_add(df, "s", s));
    assert(df_col(df, "c", int)[0] == 1);
    assert(strstr(print_to_string(df), "| s    |"));   /* Left-aligned. */
    df_free(df);
    assert(live_blocks == 0);
}

static void test_slice_and_rename(void)
{
    df_t *df = df_from(
        df_series("name", char *,  "a", "b", "c", "d", "e"),
        df_series("val",  int64_t, 1, DF_NULL, 3, DF_NULL, 5)
    );
    assert(df);

    /* Slice middle 3 rows: b(NULL), c(3), d(NULL) */
    assert(df_slice(df, 1, 3));
    assert(df_nrows(df) == 3);
    char   **n = df_col(df, "name", char *);
    int64_t *v = df_col(df, "val",  int64_t);
    assert(strcmp(n[0], "b") == 0 && strcmp(n[2], "d") == 0);
    assert(df_null_count(v) == 2 && df_is_null(v, 0) && !df_is_null(v, 1) && df_is_null(v, 2));

    /* Tail 2 rows: c(3), d(NULL) -> head 1 row: c(3) */
    assert(df_tail(df, 2) && df_nrows(df) == 2 && df_null_count(v) == 1);
    assert(df_head(df, 1) && df_nrows(df) == 1 && df_null_count(v) == 0 && v[0] == 3);

    /* Rename */
    assert(df_rename(df, "val", "score"));
    assert(!df_col(df, "val", int64_t) && df_col(df, "score", int64_t)[0] == 3);
    assert(!df_rename(df, "missing", "x") && !df_ok(df));

    df_free(df);
    assert(live_blocks == 0);
}

static void test_null_ops(void)
{
    df_t *df = df_from(
        df_series("name",  char *,  "alice", DF_NULL, "charlie", "diana"),
        df_series("age",   int64_t, 25,      30,      DF_NULL,   28),
        df_series("score", double,  95.5,    88.0,    91.2,      DF_NULL)
    );
    assert(df);

    /* Fill string nulls in-place (works on columns owned by df!) */
    char **name = df_col(df, "name", char *);
    assert(df_fill_null(name, "unknown"));
    assert(df_null_count(name) == 0 && strcmp(name[1], "unknown") == 0);

    /* Filling a column with 0 nulls is a no-op returning true */
    assert(df_fill_null(name, "ignored"));

    /* Drop rows with nulls ONLY in "age" (drops row 2: charlie; keeps row 3: diana) */
    assert(df_drop_nulls(df, "age"));
    assert(df_nrows(df) == 3);

    /* Fill numeric nulls in-place (diana's score becomes 50.0) */
    double *score = df_col(df, "score", double);
    assert(df_fill_null(score, 50.0));
    assert(df_null_count(score) == 0 && score[2] == 50.0);

    /* Test df_drop_any_null */
    df_t *df2 = df_from(
        df_series("a", int64_t, 1, DF_NULL, 3),
        df_series("b", char *,  "x", "y", DF_NULL)
    );
    assert(df_drop_any_null(df2) && df_nrows(df2) == 1);
    assert(df_col(df2, "a", int64_t)[0] == 1);

    /* OOM rollback on string df_fill_null leaves column untouched */
    char **s = df_series("s", char *, DF_NULL, DF_NULL);
    fail_after = 0; /* the one shared copy fails */
    assert(!df_fill_null(s, "hello"));
    fail_after = -1;
    assert(df_null_count(s) == 2 && df_is_null(s, 0) && df_is_null(s, 1));

    df_col_free(s);
    df_free(df2);
    df_free(df);
    assert(live_blocks == 0);
}

static void test_select_drop_clone(void)
{
    df_t *df = df_from(
        df_series("name",  char *,  "alice", DF_NULL, "charlie"),
        df_series("age",   int64_t, 25,      30,      DF_NULL),
        df_series("score", double,  95.5,    88.0,    91.2)
    );
    assert(df);

    /* Deep clone is completely independent */
    df_t *copy = df_clone(df);
    assert(copy && copy->ncols == 3 && df_nrows(copy) == 3);
    assert(strcmp(df_col(copy, "name", char *)[0], "alice") == 0);
    assert(df_is_null(df_col(copy, "name", char *), 1));
    assert(df_is_null(df_col(copy, "age", int64_t), 2));

    /* Mutating copy does not affect df */
    assert(df_select(copy, "score", "name"));
    assert(copy->ncols == 2);
    assert(strcmp(df_col_name(copy->cols[0]), "score") == 0);
    assert(strcmp(df_col_name(copy->cols[1]), "name") == 0);
    assert(df->ncols == 3);

    /* Reject missing or duplicate column names in df_select without mutating */
    assert(!df_select(copy, "score", "score") && copy->ncols == 2);
    assert(!df_select(copy, "missing") && !df_ok(copy));

    /* Drop column */
    assert(df_drop(df, "age"));
    assert(df->ncols == 2 && !df_col(df, "age", int64_t));
    assert(df_col(df, "name", char *) && df_col(df, "score", double));

    /* OOM during df_clone leaks zero blocks */
    for (long k = 0; k < 12; k++) {
        fail_after = k;
        df_t *oom = df_clone(df);
        fail_after = -1;
        if (oom) df_free(oom);
    }

    df_free(copy);
    df_free(df);
    assert(live_blocks == 0);
}


static void test_sort(void)
{
    df_t *df = df_from(
        df_series("name",  char *,  "charlie", "alice", "bob",   "diana", "eve"),
        df_series("age",   int64_t, 30,        25,      DF_NULL, 25,      19),
        df_series("score", double,  91.2,      95.5,    88.0,    99.0,    70.0)
    );
    assert(df);

    /* Sort by age ASC: 19(eve), 25(alice), 25(diana - stable!), 30(charlie), NULL(bob) */
    assert(df_sort(df, "age", DF_ASC));
    char   **n = df_col(df, "name", char *);
    int64_t *a = df_col(df, "age",  int64_t);
    assert(strcmp(n[0], "eve") == 0     && a[0] == 19);
    assert(strcmp(n[1], "alice") == 0   && a[1] == 25);
    assert(strcmp(n[2], "diana") == 0   && a[2] == 25);   /* stability check! */
    assert(strcmp(n[3], "charlie") == 0 && a[3] == 30);
    assert(strcmp(n[4], "bob") == 0     && df_is_null(a, 4));

    /* Sort by age DESC: NULL(bob) still stays last! */
    assert(df_sort(df, "age", DF_DESC));
    assert(a[0] == 30 && a[1] == 25 && a[2] == 25 && a[3] == 19 && df_is_null(a, 4));

    /* Sort by string column */
    assert(df_sort(df, "name", DF_ASC));
    assert(strcmp(n[0], "alice") == 0 && strcmp(n[4], "eve") == 0);

    /* OOM leaves dataframe completely untouched */
    fail_after = 0;
    assert(!df_sort(df, "score", DF_DESC) && !df_ok(df));
    fail_after = -1;
    assert(strcmp(n[0], "alice") == 0);

    df_free(df);
    assert(live_blocks == 0);
}

static void test_csv(void)
{
    /* Messy CSV: UTF-8 BOM, CRLF, quoted commas & escaped quotes, type promotion,
     * NULL/NA/empty cells, quoted "NULL" as a real string, and an all-null column. */
    const char *raw =
        "\xEF\xBB\xBF"
        "city,pop,score,note\r\n"
        "\"Tokyo, JP\",14000,95,NA\r\n"
        "\"He said \"\"hi\"\"\",NULL,88.5,\r\n"
        "\"NULL\",1600,N/A,\r\n"
        "Sapporo,1900,\r\n";   /* short row -> trailing nulls */

    df_t *df = df_read_csv_mem(raw, strlen(raw));
    assert(df && df->ncols == 4 && df_nrows(df) == 4);

    char   **city  = df_col(df, "city",  char *);
    int64_t *pop   = df_col(df, "pop",   int64_t);
    double  *score = df_col(df, "score", double);   /* 95 + 88.5 -> promoted to double! */
    char   **note  = df_col(df, "note",  char *);   /* all-null -> defaults to str */
    assert(city && pop && score && note);

    assert(strcmp(city[0], "Tokyo, JP") == 0);
    assert(strcmp(city[1], "He said \"hi\"") == 0);
    assert(!df_is_null(city, 2) && strcmp(city[2], "NULL") == 0); /* quoted "NULL" stays text */

    assert(pop[0] == 14000 && df_is_null(pop, 1) && pop[2] == 1600 && pop[3] == 1900);
    assert(score[0] == 95.0 && score[1] == 88.5 && df_is_null(score, 2) && df_is_null(score, 3));
    assert(df_null_count(note) == 4);

    /* Round-trip: df_write_csv -> df_read_csv */
    const char *path = "build_test_roundtrip.csv";
    assert(df_write_csv(df, path));

    df_t *rt = df_read_csv(path);
    remove(path);
    assert(rt && rt->ncols == 4 && df_nrows(rt) == 4);

    char   **rcity  = df_col(rt, "city",  char *);
    int64_t *rpop   = df_col(rt, "pop",   int64_t);
    double  *rscore = df_col(rt, "score", double);
    assert(rcity && rpop && rscore);
    assert(strcmp(rcity[0], "Tokyo, JP") == 0);
    assert(strcmp(rcity[1], "He said \"hi\"") == 0);
    assert(rpop[0] == 14000 && df_is_null(rpop, 1));
    assert(rscore[1] == 88.5 && df_is_null(rscore, 2));

    df_free(rt);
    df_free(df);

    /* OOM stress test across every allocation in df_read_csv_mem */
    for (long k = 0; k < 25; k++) {
        fail_after = k;
        df_t *oom = df_read_csv_mem(raw, strlen(raw));
        fail_after = -1;
        if (oom) df_free(oom);
    }

    assert(live_blocks == 0);
}

static void test_stats_and_describe(void)
{
    df_t *df = df_from(
        df_series("name", char *,  "a", "b", "c", "d", "e", "f", "g", "h", "i"),
        df_series("x",    int64_t, 2,   4,   4,   4,   5,   5,   7,   9,   DF_NULL)
    );
    assert(df);

    int64_t *x = df_col(df, "x", int64_t);
    assert(df_col_sum(x).type == DF_VAL_INT && df_col_sum(x).i == 40);
    assert(df_col_mean(x).type == DF_VAL_FLOAT && df_col_mean(x).f == 5.0);
    assert(df_col_min(x).i  == 2);
    assert(df_col_max(x).i  == 9);
    double sd = df_val_f64(df_col_std(x));
    assert(sd > 2.138089 && sd < 2.138091);   /* sample std: sqrt(32 / 7) */

    printf("\n--- df_describe ---\n");
    df_describe(df);

    /* A non-numeric column gives null for every statistic */
    char **n = df_col(df, "name", char *);
    assert(df_val_is_null(df_col_mean(n)) && df_val_is_null(df_col_sum(n)));
    assert(df_val_is_null(df_col_min(n)) && df_val_is_null(df_col_median(n)));
    assert(df_val_f64(df_col_mean(n)) != df_val_f64(df_col_mean(n)));

    /* OOM during df_describe leaks zero blocks */
    for (long k = 0; k < 15; k++) {
        fail_after = k;
        df_describe(df);
        fail_after = -1;
    }

    df_free(df);
    assert(live_blocks == 0);
}

static void test_groupby(void)
{
    df_t *df = df_from(
        df_series("city",  char *,  "Tokyo", "Osaka", "Tokyo", "Osaka", "Tokyo", DF_NULL),
        df_series("price", double,  100.0,   50.0,    200.0,   DF_NULL, 300.0,   40.0)
    );
    assert(df);

    assert(df_groupby(df, "city",
        df_count("orders"),
        df_sum("price",  "revenue"),
        df_mean("price", "avg_price"),
        df_min("price",  "min_price"),
        df_max("price",  "max_price")
    ));

    assert(df_nrows(df) == 3 && df->ncols == 6);
    printf("\n--- df_groupby ---\n");
    df_print(df, 0);

    char    **city = df_col(df, "city",      char *);
    int64_t  *ord  = df_col(df, "orders",    int64_t);
    double   *rev  = df_col(df, "revenue",   double);
    double   *avg  = df_col(df, "avg_price", double);
    double   *lo   = df_col(df, "min_price", double);
    double   *hi   = df_col(df, "max_price", double);
    assert(city && ord && rev && avg && lo && hi);

    /* Groups appear in first-seen order: Tokyo, Osaka, NULL */
    assert(strcmp(city[0], "Tokyo") == 0 && ord[0] == 3 && rev[0] == 600.0 && avg[0] == 200.0 && lo[0] == 100.0 && hi[0] == 300.0);
    assert(strcmp(city[1], "Osaka") == 0 && ord[1] == 2 && rev[1] == 50.0  && avg[1] == 50.0);
    assert(df_is_null(city, 2)           && ord[2] == 1 && rev[2] == 40.0);

    df_free(df);

    /* OOM stress test on df_groupby: df stays untouched and 0 blocks leak */
    for (long k = 0; k < 20; k++) {
        df_t *t = df_from(
            df_series("k", char *, "a", "b", "a"),
            df_series("v", double, 1.0, 2.0, 3.0)
        );
        fail_after = k;
        bool ok = df_groupby(t, "k", df_count("n"), df_sum("v", "s"));
        fail_after = -1;
        if (!ok) assert(!df_ok(t) && df_nrows(t) == 3);
        df_free(t);
    }

    assert(live_blocks == 0);
}

static void test_join(void)
{
    df_t *users = df_from(
        df_series("id",   int64_t, 1,       2,     3,         DF_NULL),
        df_series("name", char *,  "alice", "bob", "charlie", "ghost")
    );
    df_t *orders = df_from(
        df_series("id",     int64_t, 1,     1,     3,     99,    DF_NULL),
        df_series("amount", double,  50.0,  75.0,  20.0,  999.0, 10.0),
        df_series("name",   char *,  "o1",  "o2",  "o3",  "o4",  "o5")   /* collides -> name_right */
    );
    assert(users && orders);

    /* INNER JOIN: id=1 matches twice (50, 75), id=3 matches once (20), NULL never matches NULL */
    df_t *inner = df_join(users, orders, "id", DF_JOIN_INNER);
    assert(inner && df_nrows(inner) == 3 && inner->ncols == 4);
    int64_t *iid = df_col(inner, "id",         int64_t);
    double  *iam = df_col(inner, "amount",     double);
    char   **irn = df_col(inner, "name_right", char *);
    assert(iid && iam && irn);
    assert(iid[0] == 1 && iam[0] == 50.0 && strcmp(irn[0], "o1") == 0);
    assert(iid[1] == 1 && iam[1] == 75.0 && strcmp(irn[1], "o2") == 0);
    assert(iid[2] == 3 && iam[2] == 20.0 && strcmp(irn[2], "o3") == 0);

    /* LEFT JOIN: keeps bob (id=2 -> NULL amount) and ghost (NULL id -> NULL amount) */
    df_t *left = df_join(users, orders, "id", DF_JOIN_LEFT);
    assert(left && df_nrows(left) == 5 && left->ncols == 4);
    printf("\n--- df_join (LEFT) ---\n");
    df_print(left, 0);

    double *lam = df_col(left, "amount", double);
    char  **lnm = df_col(left, "name",   char *);
    assert(strcmp(lnm[2], "bob") == 0   && df_is_null(lam, 2));
    assert(strcmp(lnm[4], "ghost") == 0 && df_is_null(lam, 4));

    df_free(inner);
    df_free(left);

    /* OOM stress test on df_join */
    for (long k = 0; k < 25; k++) {
        fail_after = k;
        df_t *oom = df_join(users, orders, "id", DF_JOIN_LEFT);
        fail_after = -1;
        if (oom) df_free(oom);
    }

    df_free(users);
    df_free(orders);
    assert(live_blocks == 0);
}

static df_t *csv_of(const char *s) { return df_read_csv_mem(s, strlen(s)); }

/* Write a dataframe to a file and read it back. */
static df_t *round_trip(const df_t *df)
{
    const char *path = "build_test_roundtrip.csv";
    assert(df_write_csv(df, path));
    df_t *back = df_read_csv(path);
    remove(path);
    assert(back);
    return back;
}

static void test_csv_round_trip_keeps_data(void)
{
    /* A null in a one-column table must not remove the row. */
    df_t *a = df_from(df_series("x", int64_t, 1, DF_NULL, 3, DF_NULL));
    df_t *b = round_trip(a);
    assert(df_nrows(b) == 4 && df_is_null(df_col(b, "x", int64_t), 1));
    df_free(a); df_free(b);

    /* Doubles keep every bit, and whole numbers stay doubles. */
    a = df_from(df_series("v", double, 0.1 + 0.2, 1.0 / 3), df_series("w", double, 3.0, -4.0));
    b = round_trip(a);
    double *v = df_col(b, "v", double), *w = df_col(b, "w", double);
    assert(v && v[0] == 0.1 + 0.2 && v[1] == 1.0 / 3);
    assert(w && w[0] == 3.0 && w[1] == -4.0);
    df_free(a); df_free(b);

    /* Strings stay strings. */
    a = df_from(df_series("zip", char *, "00501", "02134"),
                df_series("cc",  char *, "NA", DF_NULL),
                df_series("s",   char *, "", "  "));
    b = round_trip(a);
    char **zip = df_col(b, "zip", char *), **cc = df_col(b, "cc", char *);
    char **e = df_col(b, "s", char *);
    assert(zip && strcmp(zip[0], "00501") == 0);
    assert(cc && strcmp(cc[0], "NA") == 0 && df_is_null(cc, 1));
    assert(e && !df_is_null(e, 0) && strcmp(e[0], "") == 0 && strcmp(e[1], "  ") == 0);
    df_free(a); df_free(b);
}

static void test_csv_rejects_bad_input(void)
{
    assert(!csv_of("a,b\n1,\"oops\n2,x\n") && strstr(df_error(), "quote"));
    assert(!csv_of("a,b\n\"x\"yz,1\n")    && strstr(df_error(), "quote"));
    assert(!csv_of("a,b\n1,2,3\n")        && strstr(df_error(), "row 1"));
    assert(!csv_of("a,a\n1,2\n")          && strstr(df_error(), "'a'"));
    assert(!df_read_csv("build_no_such_file.csv") && strstr(df_error(), "build_no_such_file"));

    /* Spaces after a closing quote are harmless. */
    df_t *pad = csv_of("a,b\n\"x\" \t,1\n");
    assert(pad && strcmp(df_col(pad, "a", char *)[0], "x") == 0);
    df_free(pad);

    /* Empty extra fields and short rows are still accepted. */
    df_t *df = csv_of("a,b\n1,2,\n3\n");
    assert(df && df_nrows(df) == 2 && df->ncols == 2);
    df_free(df);
}

static void test_csv_numbers(void)
{
    df_t *df = csv_of("a\n1.5\ninf\n-Infinity\n");
    double *a = df_col(df, "a", double);
    assert(a && a[1] > 1e308 && a[2] < -1e308);
    df_t *back = round_trip(df);
    assert(df_col(back, "a", double));
    df_free(df); df_free(back);

    /* An integer that does not fit stays text, so no digit is lost. */
    df = csv_of("id\n18446744073709551615\n1\n");
    char **id = df_col(df, "id", char *);
    assert(id && strcmp(id[0], "18446744073709551615") == 0);
    df_free(df);
}

static void test_nan_is_missing_in_stats(void)
{
    double zero = 0.0, nan = zero / zero;
    double *x = df_series("x", double, 1.0, nan, 3.0);
    assert(df_col_sum(x).type == DF_VAL_FLOAT && df_col_sum(x).f == 4.0 && df_col_mean(x).f == 2.0);
    assert(df_col_min(x).f == 1.0 && df_col_max(x).f == 3.0);
    assert(df_col_std(x).f > 1.41421 && df_col_std(x).f < 1.41422);
    df_col_free(x);

    double *one = df_series("one", double, 5.0);
    assert(df_val_is_null(df_col_std(one)));      /* no spread from one value */
    df_col_free(one);
}

static void test_hidden_df_null_is_refused(void)
{
    int missing = 1, before = refused;
    int64_t *c = NULL;
    assert(!df_push(c, missing ? DF_NULL : 7));
    assert(refused == before + 1 && df_len(c) == 0);
    assert(!df_series("s", int64_t, 1, (int64_t)DF_NULL));
    assert(df_push(c, 100000000) && c[0] == 100000000);   /* not a null */
    df_col_free(c);
}

static void test_duplicate_names_are_refused(void)
{
    df_t *df = df_from(df_series("a", int, 1), df_series("b", int, 2));
    assert(!df_rename(df, "a", "b") && strstr(df_error(), "'b'"));
    assert(df_rename(df, "a", "a"));
    assert(!df_add_series(df, "a", int, 3) && df->ncols == 2);
    assert(!df_groupby(df, "a", df_sum("b", "a")) && df->ncols == 2);
    df_free(df);
    assert(!df_from(df_series("a", int, 1), df_series("a", int, 2)));

    df_t *l = csv_of("id,v,v_right\n1,2,3\n"), *r = csv_of("id,v\n1,9\n");
    df_t *j = df_join(l, r, "id", DF_JOIN_INNER);
    assert(j && j->ncols == 4 && df_col(j, "v_right2", int64_t)[0] == 9);
    df_free(l); df_free(r); df_free(j);
}

static void test_join_integer_widths(void)
{
    df_t *l = df_from(df_series("id", int, 1, -1));
    df_t *r = csv_of("id,city\n1,Tokyo\n-1,Osaka\n");
    df_t *j = df_join(l, r, "id", DF_JOIN_INNER);
    assert(j && df_nrows(j) == 2 && strcmp(df_col(j, "city", char *)[1], "Osaka") == 0);
    df_free(j);

    df_t *u = df_from(df_series("id", uint32_t, 4294967295u));
    j = df_join(l, u, "id", DF_JOIN_INNER);
    assert(j && df_nrows(j) == 0);                 /* -1 is not 4294967295 */
    df_free(j); df_free(u);

    df_t *s = csv_of("id\nx\n");
    assert(!df_join(l, s, "id", DF_JOIN_INNER) && strstr(df_error(), "id"));
    df_free(l); df_free(r); df_free(s);
}

static void test_set(void)
{
    df_t *df = df_from(df_series("age",  int64_t, 30, DF_NULL),
                       df_series("name", char *,  "ann", DF_NULL));
    int64_t *age = df_col(df, "age", int64_t);
    char **name = df_col(df, "name", char *);

    assert(df_set(age, 1, 40) && age[1] == 40 && !df_is_null(age, 1));
    assert(df_null_count(age) == 0);
    assert(df_set(age, 0, DF_NULL) && df_is_null(age, 0) && df_null_count(age) == 1);
    assert(df_set(name, 1, "bob") && strcmp(name[1], "bob") == 0 && !df_is_null(name, 1));
    assert(df_set(name, 0, name[1]) && strcmp(name[0], "bob") == 0);
    assert(df_set(name, 0, name[0]) && strcmp(name[0], "bob") == 0);
    assert(df_set(name, 0, NULL) && df_is_null(name, 0));
    assert(!df_set(age, 2, 1));

    fail_after = 0;
    assert(!df_set(name, 1, "carol"));
    fail_after = -1;
    assert(strcmp(name[1], "bob") == 0);
    df_free(df);
}

static void test_error_messages(void)
{
    df_t *df = df_from(df_series("age", int64_t, 1));
    assert(!df_col(df, "age", int) && strstr(df_error(), "age"));
    assert(strstr(df_error(), "holds int64_t, not int"));      /* the same on every system */
    assert(!df_col(df, "nope", int64_t) && strstr(df_error(), "nope"));
    assert(!df_sort(df, "zzz", DF_ASC) && strstr(df_error(), "zzz"));
    assert(!df_select(df, "qqq") && strstr(df_error(), "qqq"));
    df_free(df);
}

static void test_print_small_float(void)
{
    df_t *df = df_from(df_series("p", double, 0.0004, 0.0, 2.5));
    char *out = print_to_string(df);
    assert(strstr(out, "0.0004") && strstr(out, "0.00") && strstr(out, "2.50"));
    df_free(df);
}

static df_t *csv_opts_of(const char *s, df_csv_opts o) { return df__read_csv_mem_opts(s, strlen(s), o); }

static void test_fill_null_refuses_df_null(void)
{
    int m = 1, before = refused;
    int64_t *x = df_series("x", int64_t, 1, DF_NULL);
    assert(!df_fill_null(x, DF_NULL) && df_null_count(x) == 1 && x[1] == 0);
    assert(!df_fill_null(x, m ? DF_NULL : 9) && df_null_count(x) == 1);
    assert(refused == before + 2);
    assert(df_fill_null(x, 9) && x[1] == 9);
    assert(!df_fill_null(x, DF_NULL) && refused == before + 3);   /* no nulls left: still refused */

    char **s = df_series("s", char *, "a", DF_NULL);
    assert(!df_fill_null(s, DF_NULL) && df_is_null(s, 1));
    df_col_free(x); df_col_free(s);
}

static void test_csv_binary_input(void)
{
    const char nul[] = "a,b\nxx\0yy,1\n";
    assert(!df_read_csv_mem(nul, sizeof(nul) - 1) && strstr(df_error(), "NUL"));
    const char u16[] = "\xff\xfe" "a\0\n\0";
    assert(!df_read_csv_mem(u16, sizeof(u16) - 1) && strstr(df_error(), "UTF-16"));
}

static void test_csv_options(void)
{
    df_t *df = csv_opts_of("title\n\nid\tzip\tcc\tn\n1\t00501\tNA\t-\n2\t02134\tUS\t5\n3\tx\ty\t6\n",
        (df_csv_opts){
            .delim = '\t', .skip_rows = 1, .max_rows = 2,
            .usecols = DF_COLS("zip", "cc", "n"),
            .types = DF_TYPES({"zip", DF_CSV_STRING}),
            .na_values = DF_COLS("-"),
        });
    assert(df && df->ncols == 3 && df_nrows(df) == 2);
    assert(strcmp(df_col(df, "zip", char *)[0], "00501") == 0);
    assert(strcmp(df_col(df, "cc", char *)[0], "NA") == 0);
    assert(df_is_null(df_col(df, "n", int64_t), 0));
    df_free(df);

    /* Every value quoted, as many programs export. */
    df = csv_opts_of("\"id\",\"p\",\"s\"\n\"1\",\"2.5\",\"\"\n", (df_csv_opts){ .infer_quoted = true });
    assert(df_col(df, "id", int64_t) && df_col(df, "p", double));
    assert(!df_is_null(df_col(df, "s", char *), 0));
    df_free(df);

    df = csv_opts_of("a, b\n1, \"x,y\"\n", (df_csv_opts){ .skip_space = true });
    assert(df && strcmp(df_col(df, "b", char *)[0], "x,y") == 0);
    df_free(df);

    assert(!csv_opts_of("a\n1\n", (df_csv_opts){ .usecols = DF_COLS("zz") }) && strstr(df_error(), "zz"));
    assert(!csv_opts_of("a\n1\n", (df_csv_opts){ .types = DF_TYPES({"qq", DF_CSV_INT}) })
           && strstr(df_error(), "qq"));
    assert(!csv_opts_of("a\n1\nx\n", (df_csv_opts){ .types = DF_TYPES({"a", DF_CSV_INT}) })
           && strstr(df_error(), "row 2"));

    /* A failed allocation leaks nothing. */
    long blocks = live_blocks;
    for (long k = 0; k < 40; k++) {
        fail_after = k;
        df = csv_opts_of("a,b,c\n1,x,2026-01-01\n,y,\n", (df_csv_opts){
            .usecols = DF_COLS("b", "c"), .types = DF_TYPES({"c", DF_CSV_DATE}) });
        fail_after = -1;
        df_free(df);
        assert(live_blocks == blocks);
    }
}

static void test_csv_bool_and_time(void)
{
    df_csv_opts o = { .types = DF_TYPES({"ok", DF_CSV_BOOL}, {"d", DF_CSV_DATE},
                                        {"t", DF_CSV_DATETIME}) };
    df_t *df = csv_opts_of("ok,d,t\nTRUE,1970-01-02,2026-09-01 00:06:31\n"
                           "false,1969-12-31,2024-02-29T23:59\n,,\n", o);
    assert(df);
    bool *ok = df_col(df, "ok", bool);
    df_date *d = df_col(df, "d", df_date);
    df_datetime *t = df_col(df, "t", df_datetime), want = { 0 };
    assert(ok && ok[0] && !ok[1] && df_is_null(ok, 2));
    assert(d && d[0].days == 1 && d[1].days == -1 && df_is_null(d, 2));
    assert(df_parse_datetime("2026-09-01 00:06:31", &want) && t[0].us == want.us);
    assert(!df_parse_datetime("2026-02-29", &want) && !df_parse_datetime("05/01/2026", &want));
    assert(sizeof(*d) == 4 && df_col_type(df, 0) == DF_T_BOOL);
    assert(df_col_type(df, 1) == DF_T_DATE && df_col_type(df, 2) == DF_T_DATETIME);

    df_t *copy = df_clone(df);
    char *out = print_to_string(copy);
    assert(strstr(out, "1970-01-02") && strstr(out, "2026-09-01 00:06:31")
           && strstr(out, "2024-02-29 23:59:00"));

    const char *path = "build_test_time.csv";
    assert(df_write_csv(copy, path));
    df_t *back = df__read_csv_opts(path, o);
    remove(path);
    assert(back && df_col(back, "t", df_datetime)[0].us == t[0].us && df_col(back, "d", df_date)[1].days == -1);
    df_free(df); df_free(copy); df_free(back);
}

static void test_csv_text_fast_path(void)
{
    /* A text column that is typed by the first row: nulls, blanks, repeats and a long word
     * go through the same path as the rest. */
    df_t *df = csv_of("k,v\nab,1\nNA,2\n,3\n  ,4\nab,5\nnull,6\nlonger text,7\nab,8\n");
    char **k = df_col(df, "k", char *);
    assert(df_nrows(df) == 8 && k);
    assert(strcmp(k[0], "ab") == 0 && df_is_null(k, 1) && df_is_null(k, 2) && df_is_null(k, 3));
    assert(strcmp(k[4], "ab") == 0 && df_is_null(k, 5) && strcmp(k[6], "longer text") == 0);
    assert(k[0] == k[4] && k[4] == k[7]);               /* repeats share one copy */
    assert(df_null_count(k) == 4);
    df_free(df);

    /* An empty field in a number column is null, in the first row and later. */
    df = csv_of("a,b\n1,2.5\n,\n3,\n4,5\n");
    int64_t *a = df_col(df, "a", int64_t);
    double *b = df_col(df, "b", double);
    assert(df_nrows(df) == 4 && df_is_null(a, 1) && df_is_null(b, 1) && df_is_null(b, 2));
    assert(a[2] == 3 && b[3] == 5.0 && df_null_count(a) == 1 && df_null_count(b) == 2);
    df_free(df);

    /* max_rows stops reading early, also when the rows are many. */
    char big[4096];
    size_t n = (size_t)snprintf(big, sizeof(big), "x\n");
    for (int i = 0; i < 300; i++)
        n += (size_t)snprintf(big + n, sizeof(big) - n, "%d\n", i);
    df = df_read_csv_mem_opts(big, n, .max_rows = 5);
    assert(df && df_nrows(df) == 5 && df_col(df, "x", int64_t)[4] == 4);
    df_free(df);
}

static void test_csv_bool_words(void)
{
    /* A column of true and false, in any case and with spaces, is bool. Nulls stay null. */
    df_t *df = csv_of("a\nTRUE\nfalse\n True \nNA\n\nnull\nFalse\n");
    assert(df && df_col_type(df, 0) == DF_T_BOOL);
    bool *a = df_col(df, "a", bool);
    assert(a && df_len(a) == 7 && a[0] && !a[1] && a[2] && df_is_null(a, 3) && df_is_null(a, 4)
           && df_is_null(a, 5) && !a[6]);
    df_free(df);

    /* One value that is not a word makes the column text, with the original text kept. */
    df = csv_of("a\nTRUE\nfalse\nmaybe\n");
    char **t = df_col(df, "a", char *);
    assert(t && strcmp(t[0], "TRUE") == 0 && strcmp(t[1], "false") == 0 && strcmp(t[2], "maybe") == 0);
    df_free(df);

    /* 1 and 0 are numbers, not flags: before or after the words, the column is text. */
    df = csv_of("a\ntrue\nfalse\n1\n");
    t = df_col(df, "a", char *);
    assert(t && strcmp(t[0], "true") == 0 && strcmp(t[2], "1") == 0);
    df_free(df);
    df = csv_of("a\n1\n0\ntrue\n");
    t = df_col(df, "a", char *);
    assert(t && strcmp(t[0], "1") == 0 && strcmp(t[2], "true") == 0);
    df_free(df);
    df = csv_of("a\n1\n0\n");
    assert(df && df_col_type(df, 0) == DF_T_INT64);
    df_free(df);

    /* Near misses stay text. */
    df = csv_of("a,b,c\nyes,T,y\nno,F,n\n");
    assert(df_col(df, "a", char *) && df_col(df, "b", char *) && df_col(df, "c", char *));
    df_free(df);

    /* A column of only nulls keeps its type: text. A header with no rows does not crash. */
    df = csv_of("a,b\n,NA\n,\n");
    assert(df && df_col(df, "a", char *) && df_col(df, "b", char *));
    df_free(df);
    df = csv_of("a,b\n");
    assert(df && df_nrows(df) == 0);
    df_free(df);
    df = csv_of("a\ntrue\n");
    assert(df && df_col_type(df, 0) == DF_T_BOOL && df_col(df, "a", bool)[0]);
    df_free(df);

    /* Quoted values are text, as for numbers, unless infer_quoted is set. */
    df = csv_of("a\n\"true\"\n\"false\"\n");
    assert(df && df_col(df, "a", char *));
    df_free(df);
    df_csv_opts inf = { .infer_quoted = true };
    df = csv_opts_of("a\n\"true\"\nfalse\n", inf);
    assert(df && df_col_type(df, 0) == DF_T_BOOL);
    df_free(df);

    /* A type you give wins: text stays text, and DF_CSV_BOOL still takes 1 and 0. */
    df_csv_opts as_text = { .types = DF_TYPES({"a", DF_CSV_STRING}) };
    df = csv_opts_of("a\ntrue\nfalse\n", as_text);
    assert(df && df_col(df, "a", char *) && strcmp(df_col(df, "a", char *)[0], "true") == 0);
    df_free(df);
    df_csv_opts as_bool = { .types = DF_TYPES({"a", DF_CSV_BOOL}) };
    df = csv_opts_of("a\n1\n0\ntrue\n", as_bool);
    assert(df && df_col_type(df, 0) == DF_T_BOOL && df_col(df, "a", bool)[0]
           && !df_col(df, "a", bool)[1] && df_col(df, "a", bool)[2]);
    df_free(df);

    /* Write, then read: a bool column comes back as bool; a text "true" stays text. */
    df = df_from(df_series("f", bool, true, false, DF_NULL), df_series("s", char *, "true", "x", "no"));
    assert(df);
    df_t *back = round_trip(df);
    assert(back && df_col_type(back, 0) == DF_T_BOOL && df_col(back, "f", bool)[0]
           && !df_col(back, "f", bool)[1] && df_is_null(df_col(back, "f", bool), 2));
    assert(df_col(back, "s", char *) && strcmp(df_col(back, "s", char *)[0], "true") == 0);
    df_free(back);
    df_free(df);
}

static void test_chunks_bool_words(void)
{
    /* The types come from the whole file, so a bad word in the last part makes the column
     * text in every part. */
    const char *path = "build_test_chunks_bool.csv";
    FILE *f = fopen(path, "wb");
    assert(f);
    fputs("id,flag\n", f);
    for (int i = 0; i < 100; i++)
        fprintf(f, "%d,%s\n", i, i == 99 ? "maybe" : i % 2 ? "true" : "FALSE");
    fclose(f);

    df_chunks *it = df_chunks_csv(path, (df_csv_opts){0}, 30);
    assert(it);
    size_t parts = 0, rows = 0;
    for (df_t *part; (part = df_chunks_next(it)); df_free(part)) {
        char **flag = df_col(part, "flag", char *);
        assert(flag && parts < 4);
        if (parts == 0)
            assert(strcmp(flag[0], "FALSE") == 0 && strcmp(flag[1], "true") == 0);
        rows += df_nrows(part);
        parts++;
    }
    assert(df_chunks_ok(it) && parts == 4 && rows == 100);
    df_chunks_close(it);

    /* Without the bad word, every part is bool. */
    f = fopen(path, "wb");
    assert(f);
    fputs("id,flag\n", f);
    for (int i = 0; i < 100; i++)
        fprintf(f, "%d,%s\n", i, i % 2 ? "true" : "FALSE");
    fclose(f);
    it = df_chunks_csv(path, (df_csv_opts){0}, 30);
    assert(it);
    for (df_t *part; (part = df_chunks_next(it)); df_free(part))
        assert(df_col_type(part, 1) == DF_T_BOOL);
    assert(df_chunks_ok(it));
    df_chunks_close(it);
    remove(path);
}

static void test_summarize_and_keys(void)
{
    df_t *df = csv_of("a,b,v\nx,1,10\nx,2,20\ny,1,30\nx,1,\n");
    df_t *g = df_summarize(df, DF_COLS("a", "b"), df_count("rows"), df_count_col("v", "n"),
                           df_sum("v", "s"));
    assert(g && df_nrows(g) == 3 && g->ncols == 5 && df_nrows(df) == 4 && df->ncols == 3);
    assert(df_col(g, "rows", int64_t)[0] == 2 && df_col(g, "n", int64_t)[0] == 1);
    assert(!df_summarize(df, DF_COLS("zz"), df_count("n")) && strstr(df_error(), "zz"));
    assert(df_ok(df));
    df_free(g);

    assert(df_sort_by(df, df_asc("a"), df_desc("b"), df_asc("v")));
    assert(df_col(df, "b", int64_t)[0] == 2 && df_col(df, "v", int64_t)[1] == 10);
    assert(!df_sort_by(df, df_asc("a"), df_asc("zz")) && !df_ok(df));

    df_t *r = csv_of("a,b,w\nx,1,7\ny,2,8\n");
    df_t *j = df_join_on(df, r, DF_COLS("a", "b"), DF_JOIN_INNER);
    assert(j && df_nrows(j) == 2 && j->ncols == 4);
    df_free(j); df_free(r); df_free(df);
}

static void test_exact_integers(void)
{
    int64_t *none = df_series("n", int64_t, DF_NULL);
    df__clear_error();
    assert(df_val_is_null(df_col_min(none)) && df_col_sum(none).type == DF_VAL_INT
           && df_col_sum(none).i == 0);
    assert(df_error()[0] == '\0');                       /* no value is not an error */
    df_col_free(none);

    df_t *df = csv_of("k,v\na,9007199254740993\na,0\nb,\n");
    int64_t *vals = df_col(df, "v", int64_t);
    assert(df_col_sum(vals).i == 9007199254740993LL);
    assert(df_col_max(vals).i == 9007199254740993LL);
    assert(df_col_min(vals).i == 0);
    assert(df_val_f64(df_col_sum(vals)) == 9007199254740992.0);   /* as a double it rounds */

    df_t *g = df_summarize(df, DF_COLS("k"), df_sum("v", "s"), df_max("v", "m"),
                           df_min("v", "lo"));
    assert(g && df_col(g, "s", int64_t)[0] == 9007199254740993LL);
    assert(df_col(g, "m", int64_t)[0] == 9007199254740993LL && df_col(g, "lo", int64_t)[0] == 0);
    assert(df_is_null(df_col(g, "m", int64_t), 1));
    df_free(g); df_free(df);

    df = csv_of("v\n9223372036854775807\n1\n");
    assert(df_val_is_null(df_col_sum(df_col(df, "v", int64_t))) && strstr(df_error(), "overflow"));
    assert(!df_summarize(df, DF_COLS("v"), df_sum("zz", "s")));
    df_free(df);
}

static void test_string_tools(void)
{
    char **s = df_series("s", char *, "  ToKyo\t", DF_NULL, "   ");
    assert(df_str_trim(s) && df_str_lower(s));
    assert(strcmp(s[0], "tokyo") == 0 && df_is_null(s, 1) && strcmp(s[2], "") == 0);
    assert(df_str_upper(s) && strcmp(s[0], "TOKYO") == 0);
    int *n = df_series("n", int, 1);
    assert(!df_str_trim(n));
    df_col_free(s); df_col_free(n);
}

static void test_print_newlines(void)
{
    df_t *df = df_from(df_series("note", char *, "a\nb\tc"));
    assert(strstr(print_to_string(df), "a\\nb\\tc"));
    df_free(df);
}

static df_t *dated(const char *s)
{
    return csv_opts_of(s, (df_csv_opts){ .types = DF_TYPES({"d", DF_CSV_DATE}) });
}

static void test_dates_stay_dates(void)
{
    df_t *df = dated("k,d,n\na,2026-03-01,1\na,2026-01-05,2\nb,,3\n");
    df_t *g = df_summarize(df, DF_COLS("k"), df_min("d", "first"), df_max("d", "last"));
    assert(g && df_col(g, "first", df_date) && df_is_null(df_col(g, "last", df_date), 1));
    assert(df_col(g, "first", df_date)[0].days == df_date_ymd(2026, 1, 5).days);
    char *out = print_to_string(g);
    assert(strstr(out, "2026-01-05") && strstr(out, "2026-03-01"));
    df_free(g);

    assert(!df_summarize(df, DF_COLS("k"), df_sum("d", "s")) && strstr(df_error(), "date"));
    assert(!df_summarize(df, DF_COLS("k"), df_mean("d", "s")));

    /* df_describe shows the first and last date, also when memory runs out. */
    char text[4096];
    capture_begin();
    df_describe(df);
    capture_end(text, sizeof(text));
    capture_begin();
    long blocks = live_blocks;
    for (long k = 0; k < 40; k++) {
        fail_after = k;
        df_describe(df);
        fail_after = -1;
        assert(live_blocks == blocks);
    }
    char ignored[64];
    capture_end(ignored, sizeof(ignored));
    assert(strstr(text, "2026-01-05") && strstr(text, "2026-03-01"));

    /* Small numbers beside a date column keep their digits. */
    df_t *tiny = dated("d,p\n2026-01-01,0.0004\n");
    capture_begin();
    df_describe(tiny);
    capture_end(text, sizeof(text));
    assert(strstr(text, "0.0004"));
    df_free(tiny);

    /* A column of Unix seconds becomes dates or datetimes. */
    df_derive(df, "due", df_date, i, df_date_from_unix(86400));
    assert(df_ok(df) && strstr(print_to_string(df), "1970-01-02"));
    df_derive(df, "due2", df_datetime, i, df_datetime_from_unix(86400));
    assert(df_ok(df) && strstr(print_to_string(df), "1970-01-02 00:00:00"));

    /* A date does not join to a plain integer. */
    df_t *n = df_from(df_series("d", int64_t, 86400));
    assert(!df_join(df, n, "d", DF_JOIN_INNER) && strstr(df_error(), "date"));
    df_free(n); df_free(df);
}

static void test_time_zones_and_fractions(void)
{
    df_datetime utc = { 0 }, v = { 0 };
    assert(df_parse_datetime("2026-01-05 01:00:00", &utc));
    assert(df_parse_datetime("2026-01-05T01:00:00Z", &v) && v.us == utc.us);
    assert(df_parse_datetime("2026-01-05T10:00:00+09:00", &v) && v.us == utc.us);
    assert(df_parse_datetime("2026-01-04 20:00-0500", &v) && v.us == utc.us);
    assert(!df_parse_datetime("2026-01-05Z", &v));
    assert(!df_parse_datetime("2026-01-05 01:00:00+25:00", &v));
    assert(!df_parse_datetime("2026-01-05 01:00:00.", &v));
    assert(df_parse_datetime("2026-01-05 01:00", &v) && v.us == utc.us);

    /* Up to 6 decimals of a second are kept. */
    assert(df_parse_datetime("2026-01-05 01:00:00.123", &v) && v.us == utc.us + 123000);
    assert(df_parse_datetime("2026-01-05 01:00:00.000001", &v) && v.us == utc.us + 1);
    assert(df_parse_datetime("1969-12-31 23:59:59.5", &v) && v.us == -500000);
    assert(!df_parse_datetime("2026-01-05 01:00:00.1234567", &v));
    df_date day = { 0 };
    assert(df_parse_date("2026-01-05", &day) && df_parse_date("2026-01-05 00:00:00", &day));
    assert(!df_parse_date("2026-01-05 00:00:01", &day) && !df_parse_date("2026-01-05 00:00:00.5", &day));

    df_csv_opts o = { .types = DF_TYPES({"t", DF_CSV_DATETIME}) };
    assert(!csv_opts_of("t\n2026-01-05 01:00:00.1234567\n", o));
    o.drop_fraction = true;                    /* digits beyond microseconds are dropped */
    df_t *df = csv_opts_of("t\n2026-01-05 01:00:00.1234569Z\n", o);
    assert(df && df_col(df, "t", df_datetime)[0].us == utc.us + 123456);
    df_free(df);
    df = csv_of("t\n2026-01-05 01:00:00.5\n");           /* no types: text, not a date */
    assert(df_col_type(df, 0) == DF_T_STR);
    df_free(df);
}

static void test_csv_option_checks(void)
{
    const char bad[] = { '"', '\n', '\r' };
    for (int i = 0; i < 3; i++)
        assert(!csv_opts_of("a\n1\n", (df_csv_opts){ .delim = bad[i] }) && strstr(df_error(), "delim"));

    assert(!csv_opts_of("id,v,v\n1,2,3\n", (df_csv_opts){ .usecols = DF_COLS("v") })
           && strstr(df_error(), "'v'"));
}

static void test_equal_strings_share_memory(void)
{
    df_t *df = csv_of("city,n\nTokyo,1\nOsaka,2\nTokyo,3\n,4\nTokyo,5\n");
    char **c = df_col(df, "city", char *);
    assert(c[0] == c[2] && c[0] == c[4] && c[0] != c[1] && df_is_null(c, 3));

    /* A copy of the table shares the strings, and each table can still change. */
    df_t *copy = df_clone(df);
    char **k = df_col(copy, "city", char *);
    assert(k[0] == c[0]);
    assert(df_set(k, 0, "Kyoto") && strcmp(c[0], "Tokyo") == 0 && strcmp(k[2], "Tokyo") == 0);
    assert(df_set_null(k, 2) && strcmp(c[2], "Tokyo") == 0);
    assert(df_str_upper(k) && strcmp(k[4], "TOKYO") == 0 && strcmp(c[4], "Tokyo") == 0);
    df_free(copy);

    /* A string function keeps equal results shared. */
    assert(df_str_lower(c) && strcmp(c[0], "tokyo") == 0 && c[0] == c[2] && c[0] == c[4]);

    /* A join repeats a string without copying it. */
    df_t *zone = csv_of("city,zone\ntokyo,east\n");
    df_t *j = df_join(df, zone, "city", DF_JOIN_LEFT);
    char **z = df_col(j, "zone", char *);
    assert(z[0] == df_col(zone, "zone", char *)[0] && z[0] == z[2]);
    df_free(zone);
    df_free(df);
    assert(strcmp(z[4], "east") == 0);   /* The result outlives its inputs. */
    df_filter(j, i, i % 2 == 0);
    assert(df_sort(j, "n", DF_DESC) && df_head(j, 2));
    df_free(j);

    char **f = df_series("f", char *, "x", DF_NULL, DF_NULL);
    assert(df_fill_null(f, "y") && f[1] == f[2] && strcmp(f[1], "y") == 0);
    df_col_free(f);

    /* A failed allocation leaks nothing. */
    long blocks = live_blocks;
    for (long n = 0; n < 60; n++) {
        fail_after = n;
        df_t *a = csv_of("s\n a\n a\nb\n\"\"\n");
        if (a)
            df_str_trim(df_col(a, "s", char *));
        df_t *b = a ? df_clone(a) : NULL;
        fail_after = -1;
        df_free(a); df_free(b);
        assert(live_blocks == blocks);
    }

    /* Many different strings: the reader stops looking for repeats and stays correct. */
    static char big[200000];
    size_t len = (size_t)snprintf(big, sizeof(big), "s\n");
    for (int i = 0; i < 12000; i++)
        len += (size_t)snprintf(big + len, sizeof(big) - len, "v%d\n", i);
    df_t *many = df_read_csv_mem(big, len);
    assert(df_nrows(many) == 12000 && strcmp(df_col(many, "s", char *)[11999], "v11999") == 0);
    df_free(many);
}

static void test_empty_name_and_missing_table(void)
{
    df_t *a = df_from(df_series("", int64_t, 10, 20, 30));
    df_t *b = round_trip(a);
    assert(df_nrows(b) == 3 && strcmp(df_col_name(b->cols[0]), "") == 0);
    df_free(a); df_free(b);

    assert(!df_sort(NULL, "a", DF_ASC) && strstr(df_error(), "no dataframe"));
}

static void test_derive(void)
{
    df_t *df = csv_of("fare,tip,name\n10,2,a\n0,1,b\n,3,c\n");
    int64_t *fare = df_col(df, "fare", int64_t), *tip = df_col(df, "tip", int64_t);
    char **name = df_col(df, "name", char *);

    df_derive(df, "total", int64_t, i, fare[i] + tip[i]);
    df_derive_where(df, "pct", double, i, !df_is_null(fare, i) && fare[i] > 0,
                    100.0 * (double)tip[i] / (double)fare[i]);
    df_derive(df, "copy", char *, i, name[i]);
    assert(df_ok(df) && df->ncols == 6);
    assert(df_col(df, "total", int64_t)[0] == 12);
    double *pct = df_col(df, "pct", double);
    assert(pct[0] == 20.0 && df_is_null(pct, 1) && df_is_null(pct, 2));
    assert(strcmp(df_col(df, "copy", char *)[2], "c") == 0);
    assert(df_cap(pct) == 3);                      /* no spare memory */

    df_derive(df, "total", int64_t, i, 1);          /* the name is taken */
    assert(!df_ok(df) && df->ncols == 6 && strstr(df_error(), "total"));
    df_free(df);

    df = csv_of("a\n");
    df_derive(df, "b", double, i, (double)i);
    assert(df_ok(df) && df_col(df, "b", double) && df_nrows(df) == 0);
    df_free(df);

    long blocks = live_blocks;
    for (long k = 0; k < 20; k++) {
        df = df_from(df_series("n", char *, "x", "y"));
        char **n = df_col(df, "n", char *);
        long base = live_blocks;
        fail_after = k;
        df_derive_where(df, "m", char *, i, i == 0, n[i]);
        fail_after = -1;
        if (!df_ok(df))
            assert(live_blocks == base && df->ncols == 1);
        df_free(df);
        assert(live_blocks == blocks);
    }
}

static void test_date_parts(void)
{
    df_datetime t = { 0 };
    assert(df_parse_datetime("2026-09-01 13:45:07.250", &t));      /* a Tuesday */
    assert(df_year(t) == 2026 && df_month(t) == 9 && df_day(t) == 1);
    assert(df_hour(t) == 13 && df_minute(t) == 45 && df_second(t) == 7);
    assert(df_microsecond(t) == 250000);
    assert(df_weekday(t) == 1);                            /* Monday is 0 */
    assert(df_parse_datetime("1969-12-31 23:59:59", &t));
    assert(df_year(t) == 1969 && df_month(t) == 12 && df_day(t) == 31);
    assert(df_hour(t) == 23 && df_second(t) == 59 && df_weekday(t) == 2);
    assert(df_parse_datetime("1969-12-31 23:59:59.999999", &t) && df_microsecond(t) == 999999
           && df_second(t) == 59 && t.us == -1);

    df_date d = df_date_ymd(2024, 2, 29);                  /* a Thursday */
    assert(df_year(d) == 2024 && df_month(d) == 2 && df_day(d) == 29 && df_weekday(d) == 3);
    assert(df_date_ymd(1970, 1, 1).days == 0 && df_date_ymd(1969, 12, 31).days == -1);
    assert(df_datetime_ymd_hms(2026, 9, 1, 13, 45, 7).us % 1000000 == 0);
    assert(df_datetime_unix(df_datetime_ymd_hms(1970, 1, 2, 0, 0, 1)) == 86401);
    assert(df_datetime_unix((df_datetime){ -1 }) == -1 && df_date_from_unix(-1).days == -1);
    assert(df_date_unix(df_date_ymd(1970, 1, 3)) == 172800);
    assert(df_datetime_from_unix(2).us == 2000000);
}

static void test_median(void)
{
    double zero = 0.0;
    double *x = df_series("x", double, 5, 1, DF_NULL, 3, zero / zero, 2);
    assert(df_col_median(x).f == 2.5);
    assert(df_col_quantile(x, 0.0).f == 1 && df_col_quantile(x, 1.0).f == 5);
    assert(df_col_quantile(x, 0.25).f == 1.75);
    assert(df_val_is_null(df_col_quantile(x, 1.5)));
    assert(x[0] == 5 && x[1] == 1);                        /* not reordered */
    df_col_free(x);

    df_t *df = csv_of("k,v\na,9\nb,4\na,1\nb,\nc,\na,2\n");
    df_t *g = df_summarize(df, DF_COLS("k"), df_median("v", "med"), df_count("n"));
    double *med = df_col(g, "med", double);
    assert(med && med[0] == 2 && med[1] == 4 && df_is_null(med, 2));
    df_free(g);

    long blocks = live_blocks;
    for (long k = 0; k < 20; k++) {
        fail_after = k;
        df_free(df_summarize(df, DF_COLS("k"), df_median("v", "med")));
        df_col_median(df_col(df, "v", int64_t));
        fail_after = -1;
        assert(live_blocks == blocks);
    }
    df_free(df);

    df = dated("d\n2026-01-01\n");
    assert(!df_summarize(df, DF_COLS("d"), df_median("d", "m")));
    df_free(df);
}

/* The values that tests/data/make_parquet.py writes. Every fifth row is null. */
static void check_parquet_types(const df_t *df, size_t first_row)
{
    assert(df && df->ncols == 12);
    bool     *b   = df_col(df, "b",   bool);
    int8_t   *i8  = df_col(df, "i8",  int8_t);
    uint16_t *u16 = df_col(df, "u16", uint16_t);
    int32_t  *i32 = df_col(df, "i32", int32_t);
    int64_t  *i64 = df_col(df, "i64", int64_t);
    uint64_t *u64 = df_col(df, "u64", uint64_t);
    float    *f32 = df_col(df, "f32", float);
    double   *f64 = df_col(df, "f64", double), *dec = df_col(df, "dec", double);
    char    **s   = df_col(df, "s",   char *);
    df_date  *d   = df_col(df, "d",   df_date);
    df_datetime *ts = df_col(df, "ts", df_datetime);
    assert(b && i8 && u16 && i32 && i64 && u64 && f32 && f64 && dec && s && d && ts);

    df_date day0 = { 0 };
    df_datetime ts0 = { 0 };
    assert(df_parse_date("2026-01-01", &day0) && df_parse_datetime("2026-09-01 12:00:00", &ts0));
    const char *cities[] = { "Tokyo", "Osaka", "東京", "" };

    for (size_t r = 0; r < df_nrows(df); r++) {
        size_t i = r + first_row;
        if (i % 5 == 4) {
            assert(df_is_null(b, r) && df_is_null(s, r) && df_is_null(ts, r) && df_is_null(dec, r));
            continue;
        }
        assert(b[r] == (i % 3 == 0) && i8[r] == (int)i - 25 && u16[r] == 65535 - i);
        assert(i32[r] == (int32_t)i * 1000 - 7 && i64[r] == ((int64_t)i - 25) * 1000000000000000LL);
        assert(u64[r] == UINT64_MAX - i && f32[r] == (float)i / 4 && f64[r] == (double)i / 10);
        assert(strcmp(s[r], cities[i % 4]) == 0);
        assert(d[r].days == day0.days + (int32_t)i && ts[r].us == ts0.us + (int64_t)i * 3600000000LL + 500000);   /* the file has .5 s */
        assert(dec[r] == (double)((int)i * 125 - 1000) / 100);
    }
}

static void test_parquet(void)
{
    df_t *df = df_read_parquet("tests/data/types_snappy.parquet");
    assert(df_nrows(df) == 50);
    check_parquet_types(df, 0);
    char **s = df_col(df, "s", char *);
    assert(s[0] == s[4 * 3] && s[0] != s[1]);     /* dictionary strings share memory */
    char *out = print_to_string(df);
    assert(strstr(out, "2026-01-01") && strstr(out, "2026-09-01 12:00:00"));
    df_free(df);

    df = df_read("tests/data/types_v2.parquet");   /* the format comes from the file */
    assert(df_nrows(df) == 50);
    check_parquet_types(df, 0);
    df_free(df);

    df = df_read_parquet_opts("tests/data/types_v2.parquet", .usecols = DF_COLS("s", "i32"), .max_rows = 20);
    assert(df && df->ncols == 2 && df_nrows(df) == 20 && df_col(df, "i32", int32_t)[18] == 17993
           && df_is_null(df_col(df, "i32", int32_t), 19));
    df_free(df);

    df = df_read_parquet("tests/data/delta.parquet");
    assert(df && df_col(df, "i64", int64_t)[48] == 23000000000000000LL
           && df_is_null(df_col(df, "i32", int32_t), 49));
    df_free(df);

    df = df_read_parquet("tests/data/int96.parquet");
    df_datetime ts0 = { 0 };
    assert(df_parse_datetime("2026-09-01 13:00:00.5", &ts0) && df_col(df, "ts", df_datetime)[1].us == ts0.us);
    df_free(df);

    df = df_read_parquet("tests/data/wide_decimal.parquet");
    double *w = df_col(df, "d", double);
    assert(w && w[0] == -7 && w[1] == -1 && w[2] == 0 && w[3] == 1 && w[4] == -123456);
    df_free(df);

    /* Found by fuzzing: a column named twice leaked the first name. */
    long held = live_blocks;
    assert(!df_read_parquet("tests/data/damaged_repeated_name.parquet"));
    assert(live_blocks == held);

    assert(!df_read_parquet("tests/data/zstd.parquet") && strstr(df_error(), "ZSTD"));
    assert(!df_read_parquet("tests/data/nested.parquet") && strstr(df_error(), "nested"));
    df = df_read_parquet_opts("tests/data/nested.parquet", .usecols = DF_COLS("x"));
    assert(df && df_nrows(df) == 2);
    df_free(df);
    assert(!df_read_parquet_opts("tests/data/types_v2.parquet", .usecols = DF_COLS("zz")) && strstr(df_error(), "zz"));
    assert(!df_read_parquet("tests/test_main.c") && strstr(df_error(), "not a Parquet"));

    /* Damaged files fail or load, but never crash. Failed allocations leak nothing. */
    FILE *f = fopen("tests/data/types_snappy.parquet", "rb");
    assert(f);
    static unsigned char buf[16384], bad[16384];
    size_t n = fread(buf, 1, sizeof(buf), f);
    fclose(f);
    srand(1);
    for (int k = 0; k < 3000; k++) {
        memcpy(bad, buf, n);
        size_t len = n;
        if (k % 4 == 3) len = (size_t)rand() % n;
        else bad[(size_t)rand() % n] ^= (unsigned char)(1 + rand() % 255);
        df_free(df_read_parquet_mem(bad, len, (df_parquet_opts){0}));
    }
    long blocks = live_blocks;
    for (long k = 0; k < 300; k++) {
        fail_after = k;
        df_free(df_read_parquet_mem(buf, n, (df_parquet_opts){0}));
        fail_after = -1;
        assert(live_blocks == blocks);
    }
}

static void test_csv_one_pass(void)
{
    /* An integer column that meets a decimal becomes double, even after -0. */
    df_t *df = csv_of("a,b,c\n1,-0,x\n2.5,1,1\n,2.5,\n");
    double *a = df_col(df, "a", double), *b = df_col(df, "b", double);
    assert(a && a[0] == 1.0 && a[1] == 2.5 && df_is_null(a, 2));
    assert(b && b[0] == 0.0 && 1 / b[0] < 0 && b[2] == 2.5);
    assert(strcmp(df_col(df, "c", char *)[1], "1") == 0);      /* numbers after text stay text */
    df_free(df);

    /* Numbers first, text later: the column is read again as text. */
    df = csv_of("v\n1\n2\nabc\n007\n");
    char **v = df_col(df, "v", char *);
    assert(v && strcmp(v[0], "1") == 0 && strcmp(v[3], "007") == 0);
    df_free(df);

    /* The fast number parser gives the same double as strtod. */
    df = csv_of("x\n0.1\n1e-5\n-123.456\n9007199254740993\n0.30000000000000004\n");
    double *x = df_col(df, "x", double);
    const char *texts[] = { "0.1", "1e-5", "-123.456", "9007199254740993", "0.30000000000000004" };
    for (int i = 0; i < 5; i++)
        assert(x[i] == strtod(texts[i], NULL));
    df_free(df);
}

static void test_macro_hygiene(void)
{
    /* df_set evaluates row once. */
    int *c = df_series("a", int, 1, 2, 3, 4);
    size_t i = 0;
    assert(df_set(c, i++, 9) && i == 1 && c[0] == 9 && c[1] == 2);

    /* A refused hidden DF_NULL leaves the row unchanged. */
    int flag = 0, before = refused;
    assert(!df_set(c, 1, flag ? DF_NULL : 7) && c[1] == 2 && refused == before + 1);
    df_col_free(c);

    /* df_filter counts the rows of the right table, even when its argument uses i. */
    df_t *t[2] = { df_from(df_series("x", int, 1, 2)),
                   df_from(df_series("x", int, 1, 2, 3, 4, 5, 6)) };
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wshadow"      /* the shadowing is the case under test */
    for (size_t i = 1; i < 2; i++)
        df_filter(t[i], i, true);
#pragma GCC diagnostic pop
    assert(df_nrows(t[1]) == 6);
    df_free(t[0]); df_free(t[1]);
}

static void test_sort_structs_and_oom(void)
{
    typedef struct { int a, b; } Pair;
    Pair *p = df_series("p", Pair, {1, 2}, {3, 4});
    df_t *d = df_new();
    assert(df_add(d, "p", p));
    assert(df_val_is_null(df_col_sum(p)) && df_val_is_null(df_col_min(p)));       /* a struct is not a number */
    assert(!df_summarize(d, DF_COLS("p"), df_sum("p", "s")));
    df_free(d);

    /* df_sort_by moves no row when memory runs out. */
    for (long k = 0; k < 4; k++) {
        d = df_from(df_series("a", int, 2, 1, 2, 1), df_series("b", int, 1, 2, 3, 4));
        fail_after = k;
        bool ok = df_sort_by(d, df_asc("a"), df_desc("b"));
        fail_after = -1;
        int *a = df_col(d, "a", int), *b = df_col(d, "b", int);
        if (!ok)
            assert(a[0] == 2 && b[0] == 1 && b[3] == 4);
        else
            assert(a[0] == 1 && b[0] == 4 && a[3] == 2 && b[3] == 1);
        df_free(d);
    }

    double zero = 0.0, nan = zero / zero;
    d = df_from(df_series("v", double, nan, 3, DF_NULL, -0.0, -5, 0.0, 1.0 / zero),
                df_series("id", int, 0, 1, 2, 3, 4, 5, 6));
    assert(df_sort(d, "v", DF_ASC));
    int *id = df_col(d, "id", int);
    const int asc[] = { 4, 3, 5, 1, 6, 0, 2 };          /* -0 and 0 keep their order */
    for (int i = 0; i < 7; i++) assert(id[i] == asc[i]);
    assert(df_sort(d, "v", DF_DESC));
    const int desc[] = { 6, 1, 3, 5, 4, 0, 2 };
    for (int i = 0; i < 7; i++) assert(id[i] == desc[i]);
    df_free(d);
}

static void test_csv_number_fast_path(void)
{
    /* Values that the one-scan number parser takes, and ones it must hand back. */
    df_t *df = csv_of("i,f\r\n1,0.5\r\n-12,-2.75\r\n+3,.5\r\n 4 ,5.\r\n,1e3\r\n"
                      "123456789012345678,12345678901234567.5\r\n");
    int64_t *i = df_col(df, "i", int64_t);
    double *f = df_col(df, "f", double);
    assert(i && f && df_nrows(df) == 6);
    assert(i[0] == 1 && i[1] == -12 && i[2] == 3 && i[3] == 4 && df_is_null(i, 4));
    assert(i[5] == 123456789012345678LL);
    assert(f[0] == 0.5 && f[1] == -2.75 && f[2] == 0.5 && f[3] == 5.0 && f[4] == 1000.0);
    assert(f[5] == strtod("12345678901234567.5", NULL));
    df_free(df);

    df = csv_of("a\n1\n2\n1-\n");                       /* not a number after all */
    assert(strcmp(df_col(df, "a", char *)[2], "1-") == 0);
    df_free(df);

    df = csv_opts_of("a,b\n1,2\n7,3\n", (df_csv_opts){ .na_values = DF_COLS("7") });
    assert(df_is_null(df_col(df, "a", int64_t), 1));
    df_free(df);
}

/* Every failure leaves a message. */
static void expect_error(bool failed, const char *word)
{
    assert(failed && strstr(df_error(), word));
    df__set_error("%s", "");
}

static void test_every_failure_has_a_message(void)
{
    df__set_error("%s", "");
    expect_error(!df_set_null(NULL, 0), "NULL");
    expect_error(!df_slice(NULL, 0, 1), "dataframe");
    expect_error(!df_tail(NULL, 1), "dataframe");
    expect_error(!df_drop_any_null(NULL), "dataframe");
    expect_error(!df_shrink(NULL), "dataframe");
    expect_error(!df_clone(NULL), "dataframe");
    expect_error(!df_sort(NULL, "a", DF_ASC), "dataframe");

    int *x = NULL;
    expect_error(!df_add(NULL, "x", x), "dataframe");
    expect_error(!df_from(df_series("a", int, 1), (void *)NULL), "NULL");

    int *c = df_series("c", int, 1);
    expect_error(!df_set_null(c, 5), "past the end");
    int before = refused;
    int64_t *wrong = (int64_t *)(void *)c;
    expect_error(!df_push(wrong, 1), "type");
    assert(refused > before);

    fail_after = 0;
    expect_error(!df_new(), "memory");
    int *n = NULL;
    fail_after = 0;
    expect_error(!df_push(n, 1), "memory");
    fail_after = -1;
    df_col_free(c);
}

static void test_join_kinds(void)
{
    df_t *l = df_from(df_series("id", int, 1, 2, DF_NULL, 3),
                      df_series("name", char *, "ann", "bob", "nul", "cat"));
    df_t *r = df_from(df_series("id", int64_t, 3, 1, 1, 9, DF_NULL),
                      df_series("city", char *, "Kyoto", "Tokyo", "Nara", "Oita", "Gifu"));

    df_t *j = df_join(l, r, "id", DF_JOIN_RIGHT);       /* right order */
    int *id = df_col(j, "id", int);
    char **name = df_col(j, "name", char *), **city = df_col(j, "city", char *);
    assert(df_nrows(j) == 5);
    assert(id[0] == 3 && id[1] == 1 && id[2] == 1 && id[3] == 9 && df_is_null(id, 4));
    assert(strcmp(name[0], "cat") == 0 && df_is_null(name, 3) && strcmp(city[3], "Oita") == 0);
    df_free(j);

    j = df_join(l, r, "id", DF_JOIN_OUTER);
    id = df_col(j, "id", int);
    name = df_col(j, "name", char *);
    city = df_col(j, "city", char *);
    assert(df_nrows(j) == 7);               /* 1,1 2 null 3, then 9 and the null row */
    assert(id[0] == 1 && id[1] == 1 && id[2] == 2 && df_is_null(id, 3) && id[4] == 3);
    assert(id[5] == 9 && df_is_null(name, 5) && strcmp(city[6], "Gifu") == 0 && df_is_null(id, 6));
    assert(df_is_null(city, 2) && df_null_count(id) == 2);
    df_free(j);

    j = df_join(l, r, "id", DF_JOIN_SEMI);
    assert(j->ncols == 2 && df_nrows(j) == 2 && df_col(j, "id", int)[1] == 3);
    df_free(j);

    j = df_join(l, r, "id", DF_JOIN_ANTI);
    assert(j->ncols == 2 && df_nrows(j) == 2 && df_col(j, "id", int)[0] == 2
           && df_is_null(df_col(j, "id", int), 1));
    df_free(j);

    /* Text keys come from the right where the left has no row. */
    df_t *a = df_from(df_series("k", char *, "x"), df_series("a", int, 1));
    df_t *b = df_from(df_series("k", char *, "y"), df_series("b", int, 2));
    j = df_join(a, b, "k", DF_JOIN_OUTER);
    assert(strcmp(df_col(j, "k", char *)[1], "y") == 0);
    df_free(j);

    /* A right key too large for the left key type is an error, not a wrong number. */
    df_t *small = df_from(df_series("k", int8_t, 1)), *large = df_from(df_series("k", int, 1000));
    assert(!df_join(small, large, "k", DF_JOIN_OUTER) && strstr(df_error(), "fit"));
    assert(!df_join(a, b, "k", (df_join_how)9) && strstr(df_error(), "kind"));

    long blocks = live_blocks;
    for (int how = DF_JOIN_INNER; how <= DF_JOIN_ANTI; how++) {
        for (long n = 0; n < 40; n++) {
            fail_after = n;
            df_free(df_join(l, r, "id", (df_join_how)how));
            fail_after = -1;
            assert(live_blocks == blocks);
        }
    }
    df_free(l); df_free(r); df_free(a); df_free(b); df_free(small); df_free(large);
}

static void test_top(void)
{
    srand(21);
    double zero = 0.0;
    for (int it = 0; it < 400; it++) {
        int n = rand() % 60;
        double *v = NULL;
        int *id = NULL;
        for (int i = 0; i < n; i++) {
            if (rand() % 6 == 0) df_push_null(v);
            else df_push(v, rand() % 9 == 0 ? zero / zero : (double)(rand() % 7));
            df_push(id, i);
        }
        df_t *a = df_new();
        df_add(a, "v", v);
        df_add(a, "id", id);
        df_t *b = df_clone(a);
        size_t k = (size_t)(rand() % 70);
        df_order order = rand() % 2 ? DF_ASC : DF_DESC;

        assert(df_top(a, "v", k, order));
        assert(df_sort(b, "v", order) && df_head(b, k));
        assert(df_nrows(a) == df_nrows(b));
        for (size_t i = 0; i < df_nrows(a); i++)
            assert(df_col(a, "id", int)[i] == df_col(b, "id", int)[i]);
        df_free(a);
        df_free(b);
    }
    df_t *d = df_from(df_series("x", int, 1));
    assert(!df_top(d, "nope", 1, DF_ASC) && !df_ok(d));
    df_free(d);
}

static void test_append(void)
{
    df_t *a = df_from(df_series("n", int, 1, 2), df_series("s", char *, "a", "b"));
    df_t *b = df_from(df_series("s", char *, DF_NULL, "d"), df_series("n", int, 3, DF_NULL));
    assert(df_append(a, b) && df_nrows(a) == 4);          /* matched by name */
    int *n = df_col(a, "n", int);
    char **s = df_col(a, "s", char *);
    assert(n[2] == 3 && df_is_null(n, 3) && df_is_null(s, 2) && strcmp(s[3], "d") == 0);
    assert(df_null_count(n) == 1 && df_null_count(s) == 1);

    df_t *empty = df_new();
    assert(df_append(empty, a) && df_nrows(empty) == 4);
    assert(df_append(empty, b) && df_nrows(empty) == 6);
    df_free(empty);

    df_t *wrong = df_from(df_series("n", double, 1), df_series("s", char *, "z"));
    assert(!df_append(a, wrong) && strstr(df_error(), "type") && df_nrows(a) == 4);
    assert(!df_append(a, a) && strstr(df_error(), "itself"));

    long blocks;
    for (long k = 0; k < 20; k++) {
        df_t *x = df_from(df_series("n", int, 1), df_series("s", char *, "q"));
        blocks = live_blocks;
        fail_after = k;
        bool ok = df_append(x, b);
        fail_after = -1;
        if (!ok)
            assert(df_nrows(x) == 1);
        df_free(x);
        (void)blocks;
    }
    df_free(a); df_free(b); df_free(wrong);
}

static void test_csv_narrow_types(void)
{
    df_csv_opts o = { .types = DF_TYPES({"a", DF_CSV_INT8}, {"b", DF_CSV_INT16},
                                        {"c", DF_CSV_INT32}, {"d", DF_CSV_FLOAT32}) };
    df_t *df = csv_opts_of("a,b,c,d\n-128,32767,-5,1.5\n127,,2147483647,inf\n", o);
    assert(df);
    assert(df_col(df, "a", int8_t)[0] == -128 && df_col(df, "a", int8_t)[1] == 127);
    assert(df_col(df, "b", int16_t)[0] == 32767 && df_is_null(df_col(df, "b", int16_t), 1));
    assert(df_col(df, "c", int32_t)[1] == 2147483647);
    assert(df_col(df, "d", float)[0] == 1.5f);
    df_free(df);
    assert(!csv_opts_of("a,b,c,d\n128,1,1,1\n", o) && strstr(df_error(), "'128'"));
    assert(!csv_opts_of("a,b,c,d\n1,1,1,1e300\n", o));
}

static void test_window(void)
{
    df_t *df = df_from(
        df_series("team", char *,  "r", "b", "r", "b", "r", "r"),
        df_series("v",    int64_t,  5,   2,   DF_NULL, 9,  5,  1),
        df_series("f",    double,   1.0, 2.0, 3.0, 4.0, 5.0, 6.0));
    const char *const *by = DF_COLS("team");

    assert(df_window(df, "sum", df_cumsum("v"), by));
    assert(df_window(df, "min", df_cummin("v"), by));
    assert(df_window(df, "max", df_cummax("f"), NULL));
    assert(df_window(df, "row", df_row_number(), by));
    assert(df_window(df, "rank", df_rank("v", DF_DESC), by));
    assert(df_window(df, "lag", df_lag("team", 1), NULL));
    assert(df_window(df, "lead", df_lead("v", 1), by));
    assert(df_window(df, "roll", df_rolling_mean("f", 2), by));

    int64_t *sum = df_col(df, "sum", int64_t), *mn = df_col(df, "min", int64_t);
    int64_t *row = df_col(df, "row", int64_t), *rank = df_col(df, "rank", int64_t);
    int64_t *lead = df_col(df, "lead", int64_t);
    double *mx = df_col(df, "max", double), *roll = df_col(df, "roll", double);
    char **lag = df_col(df, "lag", char *);

    assert(sum[0] == 5 && sum[1] == 2 && df_is_null(sum, 2) && sum[3] == 11 && sum[4] == 10 && sum[5] == 11);
    assert(mn[4] == 5 && mn[5] == 1);
    assert(mx[0] == 1.0 && mx[5] == 6.0);
    assert(row[0] == 1 && row[1] == 1 && row[2] == 2 && row[5] == 4);
    assert(rank[0] == 1 && rank[4] == 1 && rank[5] == 3 && df_is_null(rank, 2) && rank[3] == 1);
    assert(df_is_null(lag, 0) && strcmp(lag[1], "r") == 0 && strcmp(lag[5], "r") == 0);
    assert(lead[1] == 9 && df_is_null(lead, 3) && df_is_null(lead, 0) && lead[4] == 1);
    assert(df_is_null(roll, 0) && df_is_null(roll, 1) && roll[2] == 2.0 && roll[3] == 3.0 && roll[4] == 4.0);
    assert(df_ok(df));

    assert(!df_window(df, "x", df_cumsum("team"), NULL) && strstr(df_error(), "team"));
    assert(!df_window(df, "x", df_cumsum("zz"), NULL) && strstr(df_error(), "zz"));
    assert(!df_window(df, "x", df_cumsum("v"), DF_COLS("qq")) && strstr(df_error(), "qq"));
    assert(!df_window(df, "x", df_rolling_sum("v", 0), NULL));
    assert(!df_window(df, "sum", df_cumsum("v"), NULL) && strstr(df_error(), "sum"));
    df_free(df);

    df = df_from(df_series("v", int64_t, INT64_MAX, 1));
    assert(!df_window(df, "s", df_cumsum("v"), NULL) && strstr(df_error(), "overflow"));
    df_free(df);

    df = df_from(df_series("g", int, 1, 2, 1), df_series("v", double, 1, 2, 3));
    long blocks = live_blocks;
    for (long k = 0; k < 30; k++) {
        for (int op = 0; op < 3; op++) {
            fail_after = k;
            df_window_spec spec = op == 0 ? df_rank("v", DF_ASC) : op == 1 ? df_lag("v", 1) : df_cumsum("v");
            bool ok = df_window(df, "w", spec, DF_COLS("g"));
            fail_after = -1;
            if (ok)
                df_drop(df, "w");
        }
    }
    (void)blocks;
    df_free(df);
}

static void test_where_and_chunks(void)
{
    const char *path = "build_test_chunks.csv";
    FILE *f = fopen(path, "wb");
    assert(f);
    fputs("id,city,price\n", f);
    for (int i = 0; i < 250; i++)
        fprintf(f, "%d,%s,%s\n", i, i % 3 == 0 ? "Tokyo" : "Osaka", i == 200 ? "2.5" : i % 7 == 0 ? "" : "1");
    fclose(f);

    /* The parts add up to the whole, with the same types (price is double everywhere). */
    df_t *whole = df_read_csv(path), *all = df_new();
    df_chunks *it = df_chunks_csv(path, (df_csv_opts){0}, 40);
    assert(whole && it);
    size_t parts = 0;
    for (df_t *part; (part = df_chunks_next(it)); df_free(part)) {
        assert(df_col(part, "price", double) && df_nrows(part) <= 40);
        assert(df_append(all, part));
        parts++;
    }
    assert(df_chunks_ok(it) && parts == 7 && df_nrows(all) == 250);
    df_chunks_close(it);
    for (size_t i = 0; i < 250; i++) {
        assert(df_col(all, "id", int64_t)[i] == df_col(whole, "id", int64_t)[i]);
        assert(df_is_null(df_col(all, "price", double), i) == df_is_null(df_col(whole, "price", double), i));
    }
    df_free(all);

    /* "where" while reading equals a filter afterwards. */
    /* With every type given, there is no first pass, and the result is the same. */
    df_csv_opts typed = { .types = DF_TYPES({"id", DF_CSV_INT}, {"city", DF_CSV_STRING},
                                            {"price", DF_CSV_FLOAT}) };
    df_chunks *quick = df_chunks_csv(path, typed, 64);
    size_t rows = 0;
    for (df_t *part; (part = df_chunks_next(quick)); df_free(part)) {
        for (size_t i = 0; i < df_nrows(part); i++, rows++) {
            assert(df_col(part, "id", int64_t)[i] == df_col(whole, "id", int64_t)[rows]);
            assert(df_is_null(df_col(part, "price", double), i)
                   == df_is_null(df_col(whole, "price", double), rows));
        }
    }
    assert(df_chunks_ok(quick) && rows == 250);
    df_chunks_close(quick);

    df_t *w = df_read_csv_opts(path,
        .where = DF_WHERE(df_when("id", DF_GE, 100), df_when_text("city", DF_EQ, "Tokyo")));
    assert(keep_where(whole, df_when("id", DF_GE, 100), df_when_text("city", DF_EQ, "Tokyo")));
    assert(w && df_nrows(w) == df_nrows(whole) && df_nrows(w) == 50);
    assert(df_col(w, "id", int64_t)[0] == df_col(whole, "id", int64_t)[0]);
    df_free(w);

    w = df_read_csv_opts(path, .where = DF_WHERE(df_when("id", DF_GT, 1e9)));
    assert(w && df_nrows(w) == 0 && w->ncols == 3 && df_col(w, "price", double));
    df_free(w);
    w = df_read_csv_opts(path, .max_rows = 10, .where = DF_WHERE(df_when("id", DF_LT, 5)));
    assert(w && df_nrows(w) == 5);
    df_free(w);

    /* A null passes no condition; the wrong kind of condition is refused. */
    assert(keep_where(whole, df_when("price", DF_NE, 99)) && df_null_count(df_col(whole, "price", double)) == 0);
    assert(!keep_where(whole, df_when("city", DF_EQ, 1)) && strstr(df_error(), "city"));
    assert(!df_read_csv_opts(path, .where = DF_WHERE(df_when("zz", DF_EQ, 1)))
           && strstr(df_error(), "zz"));
    df_free(whole);

    long blocks = live_blocks;
    for (long k = 0; k < 60; k++) {
        fail_after = k;
        df_t *x = df_read_csv_opts(path, .na_values = DF_COLS("NA"),
                                   .where = DF_WHERE(df_when_text("city", DF_EQ, "Tokyo")));
        fail_after = -1;
        df_free(x);
        assert(live_blocks == blocks);
    }
    remove(path);

    f = fopen(path, "wb");
    fputs("a\n1\n2\n\"open\n", f);
    fclose(f);
    assert(!df_chunks_csv(path, (df_csv_opts){0}, 1) && strstr(df_error(), "row 3"));
    remove(path);

    /* Parquet: one part per row group, and groups that cannot match are skipped. */
    it = df_chunks_parquet("tests/data/groups.parquet",
                           (df_parquet_opts){ .where = DF_WHERE(df_when("n", DF_GE, 80)) });
    df_t *part = df_chunks_next(it);
    assert(part && df_nrows(part) == 20 && df_col(part, "n", int32_t)[0] == 80);
    df_free(part);
    assert(!df_chunks_next(it) && df_chunks_ok(it) && df_chunks_skipped(it) == 3);
    df_chunks_close(it);

    df_t *p = df_read_parquet_opts("tests/data/groups.parquet",
        .where = DF_WHERE(df_when("n", DF_LT, 30), df_when_text("s", DF_NE, "row0")));
    assert(p && df_nrows(p) == 29 && df_col(p, "n", int32_t)[28] == 29);
    df_free(p);
    p = df_read_parquet_opts("tests/data/groups.parquet", .where = DF_WHERE(df_when("n", DF_GT, 1000)));
    assert(p && df_nrows(p) == 0 && p->ncols == 2);
    df_free(p);

    blocks = live_blocks;
    for (long k = 0; k < 80; k++) {
        fail_after = k;
        df_t *x = df_read_parquet_opts("tests/data/groups.parquet", .where = DF_WHERE(df_when("n", DF_GE, 40)));
        fail_after = -1;
        df_free(x);
        assert(live_blocks == blocks);
    }
}

static char *file_text(const char *path)
{
    static char text[512];
    FILE *f = fopen(path, "rb");
    assert(f);
    size_t n = fread(text, 1, sizeof(text) - 1, f);
    text[n] = '\0';
    fclose(f);
    remove(path);
    return text;
}

static void test_write_options(void)
{
    const char *path = "build_test_opts.csv";
    df_t *df = df_from(df_series("s", char *, "274.59", "a;b", "plain"),
                       df_series("x", double, 1234567.891, -1000.0, 0.5),
                       df_series("n", int, 1000000, -5, DF_NULL));

    assert(df_write_csv_opts(df, path, .quote = DF_QUOTE_NEEDED));
    assert(strcmp(file_text(path), "s,x,n\n274.59,1234567.891,1000000\na;b,-1000.0,-5\nplain,0.5,\n") == 0);

    assert(df_write_csv_opts(df, path,
        .delim = ';', .float_decimals = 2, .thousands_sep = ',', .quote = DF_QUOTE_NEEDED));
    assert(strcmp(file_text(path), "s;x;n\n274.59;1,234,567.89;1000000\n\"a;b\";-1,000.00;-5\nplain;0.50;\n") == 0);

    /* A separator equal to the delimiter makes the number quoted. */
    assert(df_write_csv_opts(df, path, .float_decimals = -1, .thousands_sep = ','));
    assert(strstr(file_text(path), "\"274.59\",\"1,234,568\",1000000"));
    assert(df_write_csv_opts(df, path, .thousands_sep = ',',
                                                        .group_cols = DF_COLS("n")));
    assert(strstr(file_text(path), "1234567.891,\"1,000,000\""));

    assert(df_write_csv_opts(df, path, .quote = DF_QUOTE_ALL));
    assert(strstr(file_text(path), "\"plain\",0.5,"));
    assert(!df_write_csv_opts(df, path, .delim = '"'));

    capture_begin();
    df_print_with(df, .float_decimals = 1, .thousands_sep = ',');
    char out[2048];
    capture_end(out, sizeof(out));
    assert(strstr(out, "1,234,567.9") && strstr(out, "-1,000.0"));
    assert(strstr(out, "1000000") && !strstr(out, "1,000,000"));    /* integers stay whole */

    capture_begin();
    df_print_with(df, .thousands_sep = ',', .group_cols = DF_COLS("n"));
    capture_end(out, sizeof(out));
    assert(strstr(out, "1,000,000") && strstr(out, "1234567.89"));
    assert(!df_write_csv_opts(df, path, .thousands_sep = ',',
                                                         .group_cols = DF_COLS("zz")));
    df_free(df);
}

static void test_bad_as_null(void)
{
    df_csv_opts o = { .types = DF_TYPES({"x", DF_CSV_FLOAT}, {"n", DF_CSV_INT8},
                                        {"d", DF_CSV_DATE}) };
    const char *text = "x,n,d\n1.5,2,2021-02-28\noops,300,2021-02-30\n3,x,\n";
    assert(!csv_opts_of(text, o));
    o.bad_as_null = true;
    df_t *df = csv_opts_of(text, o);
    assert(df && df_nrows(df) == 3);
    assert(df_null_count(df_col(df, "x", double)) == 1 && df_col(df, "x", double)[2] == 3);
    assert(df_null_count(df_col(df, "n", int8_t)) == 2);
    assert(df_null_count(df_col(df, "d", df_date)) == 2);
    df_free(df);
}

static void test_replace_fill_round(void)
{
    df_t *df = df_from(df_series("a", char *, "1", "2"), df_series("b", int, 10, 20),
                       df_series("c", int, 7, 8));
    char **a = df_col(df, "a", char *);
    df_derive_replace(df, "a", double, i, strtod(a[i], NULL) * 2);
    assert(df_ok(df) && df->ncols == 3 && df_col_at(df, 0, double));       /* same place */
    assert(df_col(df, "a", double)[1] == 4);

    int *b = df_col(df, "b", int);
    df_derive_replace_where(df, "b", int, i, b[i] > 10, b[i]);
    assert(df_is_null(df_col(df, "b", int), 0) && df_col(df, "b", int)[1] == 20);

    int *x = df_series("x", int, 1);
    assert(!df_replace(df, "b", x) && strstr(df_error(), "rows"));
    assert(!df_replace(df, "zz", x) && strstr(df_error(), "zz"));
    df_col_free(x);
    df_free(df);

    df = df_from(df_series("lat", double, 1.0, DF_NULL, 3.0, DF_NULL),
                 df_series("prov", char *, "a", "a", "a", "b"));
    assert(df_window(df, "avg", df_group_mean("lat"), DF_COLS("prov")));
    assert(df_col(df, "avg", double)[1] == 2.0 && df_is_null(df_col(df, "avg", double), 3));
    assert(df_window(df, "sum", df_group_sum("lat"), DF_COLS("prov")));
    assert(df_window(df, "lo", df_group_min("lat"), NULL) && df_window(df, "hi", df_group_max("lat"), NULL));
    assert(df_col(df, "sum", double)[0] == 4 && df_col(df, "lo", double)[3] == 1
           && df_col(df, "hi", double)[0] == 3);
    assert(df_fill_null_from(df, "lat", "avg"));
    assert(df_col(df, "lat", double)[1] == 2.0 && df_is_null(df_col(df, "lat", double), 3));
    assert(df_null_count(df_col(df, "lat", double)) == 1);
    assert(!df_fill_null_from(df, "prov", "avg") && strstr(df_error(), "types"));
    df_free(df);

    df = df_from(df_series("x", double, 2.345, -2.5, 1e300), df_series("f", float, 1.25f, 0, 0),
                 df_series("n", int, 5, 6, 7));
    assert(df_round(df, 0) && df_col(df, "x", double)[1] == -3 && df_col(df, "x", double)[2] == 1e300);
    assert(df_col(df, "f", float)[0] == 1 && df_col(df, "n", int)[0] == 5);
    assert(!df_round(df, -1));
    df_free(df);
}

static void test_nunique_share_and_types(void)
{
    df_t *df = df_from(df_series("g", int, 1, 1, 1, 2, 2),
                       df_series("v", char *, "a", "b", "a", DF_NULL, DF_NULL),
                       df_series("big", bool, true, false, true, true, true));
    df_t *s = df_summarize(df, DF_COLS("g"), df_nunique("v", "n"), df_mean("big", "share"));
    assert(s && df_col(s, "n", int64_t)[0] == 2 && df_col(s, "n", int64_t)[1] == 0);
    assert(df_col(s, "share", double)[0] > 0.66 && df_col(s, "share", double)[0] < 0.67);
    assert(df_col(s, "share", double)[1] == 1.0);
    df_free(s);

    assert(df_col_type(df, 0) == DF_T_INT && df_col_type(df, 1) == DF_T_STR);
    assert(df_col_type(df, 2) == DF_T_BOOL && df_col_type(df, 9) == DF_T_OTHER);
    df_t *c = csv_of("n\n1\n");
    assert(df_col_type(c, 0) == DF_T_INT64);
    df_free(c);

    assert(df_ok(df));
    df_set_failed(df, "my check failed");
    assert(!df_ok(df) && strcmp(df_error(), "my check failed") == 0);
    df_set_failed(NULL, "nothing");

    for (long k = 0; k < 25; k++) {
        long blocks = live_blocks;
        fail_after = k;
        df_free(df_summarize(df, DF_COLS("g"), df_nunique("v", "n")));
        fail_after = -1;
        assert(live_blocks == blocks);
    }
    df_free(df);
}

static void test_error_of(void)
{
    df_t *df = df_from(df_series("y", int64_t, 1, 2, 3));
    assert(df_error_of(df)[0] == '\0');

    int *bad = df_require_col(df, "y", int);               /* the wrong type */
    assert(!bad && !df_ok(df));
    assert(strstr(df_error_of(df), "holds int64_t"));

    /* Later calls replace df_error, but not the message kept on df. */
    assert(!df_col(df, "nope", double));
    assert(!df_window(df, "w", df_cumsum("missing"), NULL));
    assert(strstr(df_error_of(df), "holds int64_t"));

    df_set_failed(NULL, "mine");                           /* NULL df is allowed */
    assert(strcmp(df_error(), "mine") == 0 && strcmp(df_error_of(NULL), "mine") == 0);
    df_set_failed(df, "second");                           /* the first message stays */
    assert(strstr(df_error_of(df), "holds int64_t"));
    df_free(df);
}

static void test_require_format_nunique(void)
{
    df_t *df = df_from(df_series("y", int, 2021, 2022), df_series("c", char *, "a", "b"),
                       df_series("z", double, -0.001, -0.0));
    int *y = df_require_col(df, "y", int);
    char **c = df_require_col(df, "c", char *);
    assert(y && c && df_ok(df));
    df_derive_format(df, "label", i, "%d-%s", y[i], c[i]);
    df_derive_format_where(df, "late", i, y[i] > 2021, "%0300d", y[i]);   /* longer than any buffer */
    assert(df_ok(df) && strcmp(df_col(df, "label", char *)[1], "2022-b") == 0);
    assert(df_is_null(df_col(df, "late", char *), 0) && strlen(df_col(df, "late", char *)[1]) == 300);

    assert(df_round(df, 2));
    double *z = df_col(df, "z", double);
    assert(z[0] == 0 && 1 / z[0] < 0 && 1 / z[1] < 0);         /* the sign stays */

    assert(df_col_nunique(c) == 2 && df_col_nunique(y) == 2 && df_col_nunique(z) == 1);
    int *holes = df_series("h", int, 5, DF_NULL, 5, DF_NULL);
    assert(df_col_nunique(holes) == 1 && df_col_nunique(NULL) == 0);
    df_col_free(holes);

    size_t cols = df->ncols;
    double *missing = df_require_col(df, "nope", double);
    assert(!missing && !df_ok(df) && strstr(df_error(), "nope"));
    int evaluated = 0;
    df_derive(df, "x", double, i, (evaluated++, missing[i]));  /* must not run */
    df_derive_replace(df, "y", double, i, missing[i]);
    df_derive_format(df, "t", i, "%f", missing[i]);
    assert(evaluated == 0 && df->ncols == cols && strstr(df_error(), "nope"));
    df_free(df);

    df = df_from(df_series("y", int, 1));
    assert(!df_require_col(df, "y", double) && !df_ok(df));    /* wrong type */
    df_free(df);
    assert(!df_require_col((df_t *)NULL, "y", int));

    df = df_from(df_series("y", int, 1, 2));
    for (long k = 0; k < 12; k++) {
        long blocks = live_blocks;
        df_t *d = df_from(df_series("y", int, 1, 2));
        fail_after = k;
        df_derive_format(d, "t", i, "%zu", i);
        fail_after = -1;
        df_free(d);
        assert(live_blocks == blocks);
    }
    df_free(df);
}

static int eval_df_count = 0;
static df_t *eval_df_once(df_t *df)
{
    eval_df_count++;
    return df;
}

static int eval_name_count = 0;
static const char *eval_name_once(const char *name)
{
    eval_name_count++;
    return name;
}

/* Bug regressions: core columns, empty type flags, macros, and error messages. */
static void test_core_regressions(void)
{
    /* Empty typed columns must keep is_flt and is_uns after df_append. */
    df_t *df = df_from(df_series("id", int64_t, 1, 2));
    df_filter(df, i, i > 100);
    df_derive(df, "price", double, i, (double)i);
    df_derive(df, "u64", uint64_t, i, (uint64_t)i);
    df_t *more = df_from(
        df_series("id", int64_t, 3, 4),
        df_series("price", double, 1.5, -10.0),
        df_series("u64", uint64_t, UINT64_MAX, 100ULL));
    assert(df_append(df, more));
    assert(df_col_sum(df_col(df, "price", double)).type == DF_VAL_FLOAT);
    assert(df_col_sum(df_col(df, "price", double)).f == -8.5);
    assert(df_col_min(df_col(df, "u64", uint64_t)).i == 100);
    assert(df_val_is_null(df_col_max(df_col(df, "u64", uint64_t))));   /* UINT64_MAX is too big */
    assert(df_sort(df, "price", DF_ASC));
    assert(df_col(df, "price", double)[0] == -10.0 && df_col(df, "price", double)[1] == 1.5);
    assert(df_sort(df, "u64", DF_ASC));
    assert(df_col(df, "u64", uint64_t)[0] == 100ULL
           && df_col(df, "u64", uint64_t)[1] == UINT64_MAX);
    df_free(df);
    df_free(more);

    /* df_add NULL typed pointer and df_derive_replace on 0-row df. */
    df = df_new();
    double *empty_d = NULL;
    uint8_t *empty_u8 = NULL;
    assert(df_add(df, "d", empty_d) && df_add(df, "u8", empty_u8));
    df_derive_replace(df, "d", double, i, (double)i);
    more = df_from(df_series("d", double, 2.5), df_series("u8", uint8_t, (uint8_t)200));
    assert(df_append(df, more));
    assert(df_col_sum(df_col(df, "d", double)).f == 2.5);
    assert(df_col_sum(df_col(df, "u8", uint8_t)).i == 200);
    df_free(df);
    df_free(more);

    /* df_filter skips evaluation on a failed dataframe (safe after df_require_col). */
    df = df_from(df_series("sales", double, 10.0, 20.0, 30.0));
    double *tax = df_require_col(df, "tax", double);
    assert(!tax && !df_ok(df));
    df_filter(df, i, !df_is_null(tax, i) && tax[i] > 0.0);
    assert(!df_ok(df) && df_nrows(df) == 3);
    df_free(df);

    /* df__is_uns agrees with platform signedness of plain char. */
    assert(df__is_uns((char)0) == ((char)-1 > 0));

    /* Hidden DF_NULL is still caught when '{' appears in the expression. */
    int *a = NULL;
    char ch = '{';
    int before = refused;
    assert(!df_push(a, ch == '{' ? DF_NULL : 7));
    assert(refused == before + 1 && df_len(a) == 0);
    assert(df_push(a, 1));
    assert(!df_set(a, 0, ch == '{' ? DF_NULL : 99));
    assert(refused == before + 2 && a[0] == 1);
    df_col_free(a);
    int *bad_s = df_series("b", int, (int){DF_NULL}, 5);
    assert(!bad_s && refused == before + 3);
    typedef struct { int x; int y; } pair_t;
    pair_t *ps = df_series("p", pair_t, {1, 2}, {DF_NULL});
    assert(ps && df_len(ps) == 2 && df_is_null(ps, 1));
    df_col_free(ps);

    /* Single-evaluation in df_set, df_fill_null, df_filter, df_derive*, df_add_series. */
    int *cols[2] = { df_series("c0", int, 1, DF_NULL), df_series("c1", int, 2, DF_NULL) };
    int k = 0;
    assert(df_set(cols[k++], 0, 99) && k == 1 && cols[0][0] == 99);
    assert(df_fill_null(cols[k++], 77) && k == 2 && cols[1][1] == 77);
    df_col_free(cols[0]);
    df_col_free(cols[1]);

    df = df_from(df_series("x", int, 1, 2, 3));
    eval_df_count = 0;
    df_filter(eval_df_once(df), i, i < 3);
    assert(eval_df_count == 1);
    eval_df_count = 0;
    df_derive(eval_df_once(df), "y", int, i, (int)i);
    assert(eval_df_count == 1);
    eval_df_count = 0;
    df_derive_format(eval_df_once(df), "s", i, "%zu", i);
    assert(eval_df_count == 1);
    eval_df_count = 0;
    df_derive_replace(eval_df_once(df), "y", int, i, (int)(i * 2));
    assert(eval_df_count == 1);
    eval_name_count = 0;
    assert(df_add_series(df, eval_name_once("z"), int, 7, 8, 9));
    assert(eval_name_count == 1 && df_col(df, "z", int)[2] == 9);
    df_free(df);

    /* Missing df__set_error paths in df_col.c. */
    df__set_error("STALE");
    assert(!df_series(NULL, int, 1, 2) && strcmp(df_error(), "STALE") != 0);

    int *pnull = df_series("p", int, 1);
    df__set_error("STALE");
    fail_after = 0;
    assert(!df_push_null(pnull));
    fail_after = -1;
    assert(strcmp(df_error(), "STALE") != 0);
    df_col_free(pnull);

    char **sc = df_series("s", char *, "a");
    df__set_error("STALE");
    fail_after = 0;
    assert(!df_set(sc, 0, "b"));
    fail_after = -1;
    assert(strcmp(df_error(), "STALE") != 0 && strcmp(sc[0], "a") == 0);
    df_col_free(sc);

    df = df_new();
    int *c2 = df_series("c", int, 1);
    for (long f = 0; f < 2; f++) {
        df__set_error("STALE");
        fail_after = f;
        bool ok = df_add(df, "c", c2);
        fail_after = -1;
        assert(!ok && strcmp(df_error(), "STALE") != 0);
        df_free(df);
        df = df_new();
    }
    df_col_free(c2);
    df_free(df);
}

/* Bug regressions: df_ops.c and df_print.c. */
static void test_ops_print_regressions(void)
{
    /* df_append pairs duplicate unnamed ("") columns 1-to-1 and rejects mismatches. */
    df_t *d1 = df_read_csv_mem("a,,b,\n1,10,2,20\n", 15);
    df_t *d2 = df_read_csv_mem("a,,b,\n3,30,4,40\n", 15);
    assert(d1 && d2 && df_append(d1, d2));
    assert(df_col_at(d1, 1, int64_t)[1] == 30 && df_col_at(d1, 3, int64_t)[1] == 40);
    df_free(d1);
    df_free(d2);

    d1 = df_read_csv_mem(",\n1,hi\n", 7);
    d2 = df_read_csv_mem(",\n2,yo\n", 7);
    assert(d1 && d2 && df_append(d1, d2));
    assert(df_col_at(d1, 0, int64_t)[1] == 2 && strcmp(df_col_at(d1, 1, char *)[1], "yo") == 0);
    df_free(d1);
    df_free(d2);

    d1 = df_read_csv_mem(",\n1,2\n", 6);
    d2 = df_read_csv_mem(",other\n3,hi\n", 12);
    assert(d1 && d2 && !df_append(d1, d2));
    df_free(d1);
    df_free(d2);

    /* df_append OOM sweep leaks nothing and keeps df intact. */
    for (long k = 0; k < 6; k++) {
        d1 = df_from(df_series("", int, 1), df_series("s", char *, "a"));
        d2 = df_from(df_series("", int, 2), df_series("s", char *, "b"));
        fail_after = k;
        bool ok = df_append(d1, d2);
        fail_after = -1;
        assert(df_nrows(d1) == (ok ? 2 : 1));
        df_free(d1);
        df_free(d2);
    }

    /* df_str_trim must not strip UTF-8 trailing 0xA0 bytes under UTF-8 locales. */
    const char *old_loc = setlocale(LC_ALL, NULL);
    char saved_loc[128] = "C";
    if (old_loc && strlen(old_loc) < sizeof(saved_loc))
        strcpy(saved_loc, old_loc);
    (void)setlocale(LC_ALL, "en_US.UTF-8");
    char **u8 = df_series("s", char *, "  voil\xC3\xA0  ", "  \xCE\xA0  ", "  \xF0\x9F\x98\xA0  ");
    assert(df_str_trim(u8));
    assert(strcmp(u8[0], "voil\xC3\xA0") == 0);
    assert(strcmp(u8[1], "\xCE\xA0") == 0);
    assert(strcmp(u8[2], "\xF0\x9F\x98\xA0") == 0);
    df_col_free(u8);
    (void)setlocale(LC_ALL, saved_loc);

    /* df_print must print 1..8-byte DF_T_OTHER structs as <Nb>, never as ints. */
    typedef struct { int x; int y; } pt8_t;
    typedef struct { uint8_t r, g, b, a; } rgba4_t;
    typedef struct { uint8_t r, g, b; } rgb3_t;
    df_t *stdf = df_from(
        df_series("pt8", pt8_t, {1, 2}),
        df_series("rgba4", rgba4_t, {1, 2, 3, 255}),
        df_series("rgb3", rgb3_t, {1, 2, 3}));
    char *out = print_to_string(stdf);
    assert(strstr(out, "<8b>") && strstr(out, "<4b>") && strstr(out, "<3b>"));
    assert(!df__groups_digits(df_col(stdf, "pt8", pt8_t), DF_COLS("pt8")));
    df_free(stdf);

    /* df_top must leave df completely untouched on OOM. */
    for (long k = 0; k < 12; k++) {
        df_t *t = df_from(df_series("x", int, 5, 3, 4, 2, 1),
                          df_series("s", char *, "e", "c", "d", "b", "a"));
        fail_after = k;
        bool ok = df_top(t, "x", 3, DF_ASC);
        fail_after = -1;
        if (!ok) {
            assert(!df_ok(t) && df_nrows(t) == 5);
            assert(df_col(t, "x", int)[0] == 5 && df_col(t, "x", int)[4] == 1);
            assert(strcmp(df_col(t, "s", char *)[0], "e") == 0);
        } else {
            assert(df_ok(t) && df_nrows(t) == 3);
            assert(df_col(t, "x", int)[0] == 1 && df_col(t, "x", int)[2] == 3);
            assert(strcmp(df_col(t, "s", char *)[0], "a") == 0);
        }
        df_free(t);
    }

    /* df_select / df_drop on empty df and after dropping all columns set df_error(). */
    df_t *empty = df_new();
    df__set_error("STALE");
    assert(!df_select(empty, "a") && strcmp(df_error(), "STALE") != 0);
    df__set_error("STALE");
    assert(!df_drop(empty, "a") && strcmp(df_error(), "STALE") != 0);
    df_free(empty);

    df_t *one = df_from(df_series("a", int, 1));
    assert(df_drop(one, "a") && one->ncols == 0);
    df__set_error("STALE");
    assert(!df_select(one, "a") && strcmp(df_error(), "STALE") != 0);
    df__set_error("STALE");
    assert(!df_drop(one, "a") && strcmp(df_error(), "STALE") != 0);
    df_free(one);

    /* df_fill_null(str_col, NULL) consistently fails and sets df_error(). */
    char **s0 = df_series("s", char *, "a", "b");
    df__set_error("STALE");
    assert(!df_fill_null(s0, (char *)NULL) && strcmp(df_error(), "STALE") != 0);
    df_col_free(s0);

    char **s1 = df_series("s", char *, "a", DF_NULL);
    df__set_error("STALE");
    assert(!df_fill_null(s1, (char *)NULL) && strcmp(df_error(), "STALE") != 0);
    assert(df_is_null(s1, 1) && df_null_count(s1) == 1);
    df_col_free(s1);

    /* Overlong UTF-8, surrogates, and >U+10FFFF decode to U+FFFD with length 1. */
    uint32_t cp = 0;
    assert(df__u8_dec("\xE0\x80\x8A", 3, &cp) == 1 && cp == 0xFFFD);
    assert(df__u8_dec("\xED\xA0\x80", 3, &cp) == 1 && cp == 0xFFFD);
    assert(df__u8_dec("\xF4\x90\x80\x80", 4, &cp) == 1 && cp == 0xFFFD);
}

/* Bug regressions: df_agg.c and df_window.c. */
static void test_agg_window_regressions(void)
{
    /* Duplicate keys in df_join_on are rejected cleanly with zero leaks. */
    df_t *l = df_from(df_series("k", char *, "a"));
    df_t *r = df_from(df_series("k", char *, "a", "b"));
    assert(!df_join_on(l, r, DF_COLS("k", "k"), DF_JOIN_OUTER));
    assert(strstr(df_error(), "duplicate"));
    assert(!df_join_on(l, r, DF_COLS("k", "k"), DF_JOIN_RIGHT));
    df_free(l);
    df_free(r);

    /* df_describe on INT64_MAX and >2^53 datetimes: exact microseconds, no UBSan. */
    df_datetime *ts = df_series("ts", df_datetime, ((df_datetime){ 9007199254740993LL }),
                                ((df_datetime){ INT64_MAX }));
    df_t *dts = df_from(ts);
    char desc[1024];
    capture_begin();
    df_describe(dts);
    capture_end(desc, sizeof(desc));
    assert(strstr(desc, "294247-01-10 04:00:54.775807"));
    df_free(dts);

    /* df_group_min / df_group_max detect uint64_t > INT64_MAX overflow. */
    df_t *u = df_from(df_series("g", int, 1, 1),
                      df_series("v", uint64_t, UINT64_MAX, 5ULL));
    df_t *u2 = df_clone(u);
    assert(!df_window(u, "mn", df_group_min("v"), DF_COLS("g")));
    assert(strstr(df_error(), "overflow"));
    assert(!df_window(u2, "mx", df_group_max("v"), DF_COLS("g")));
    assert(strstr(df_error(), "overflow"));
    df_free(u);
    df_free(u2);

    /* df_rolling_sum / df_rolling_mean unpoisoned by Inf, overflow, large finite, huge size. */
    double zero = 0.0, inf = 1.0 / zero;
    df_t *rw = df_from(df_series("x", double, 1.0, inf, 2.0, 3.0, 4.0));
    assert(df_window(rw, "rs", df_rolling_sum("x", 2), NULL));
    assert(df_window(rw, "rm", df_rolling_mean("x", 2), NULL));
    assert(df_window(rw, "rbig", df_rolling_sum("x", SIZE_MAX), NULL));
    double *rs = df_col(rw, "rs", double), *rm = df_col(rw, "rm", double);
    assert(!df_is_null(rs, 3) && rs[3] == 5.0 && rs[4] == 7.0);
    assert(!df_is_null(rm, 3) && rm[3] == 2.5 && rm[4] == 3.5);
    assert(df_null_count(df_col(rw, "rbig", double)) == 5);
    df_free(rw);

    rw = df_from(df_series("x", double, 1e308, 1e308, 1.0, 2.0, 3.0));
    assert(df_window(rw, "rs", df_rolling_sum("x", 2), NULL));
    assert(df_col(rw, "rs", double)[3] == 3.0 && df_col(rw, "rs", double)[4] == 5.0);
    df_free(rw);

    rw = df_from(df_series("x", double, 1e20, 1.0));
    assert(df_window(rw, "r1", df_rolling_sum("x", 1), NULL));
    assert(df_col(rw, "r1", double)[1] == 1.0);
    df_free(rw);

    /* Rolling window OOM sweep. */
    for (long k = 0; k < 8; k++) {
        rw = df_from(df_series("x", double, 1.0, 2.0, 3.0, 4.0));
        fail_after = k;
        bool ok = df_window(rw, "rs", df_rolling_sum("x", 2), NULL);
        fail_after = -1;
        if (ok) assert(df_col(rw, "rs", double)[3] == 7.0);
        df_free(rw);
    }

    /* Quantile / median on equal infinities and [-DBL_MAX, +DBL_MAX]. */
    double *qi = df_series("x", double, inf, inf);
    assert(df_col_median(qi).f == inf);
    df_col_free(qi);
    double *qni = df_series("x", double, -inf, -inf);
    assert(df_col_median(qni).f == -inf);
    df_col_free(qni);
    double *qm = df_series("x", double, -DBL_MAX, DBL_MAX);
    assert(df_col_median(qm).f == 0.0);
    double q25 = df_col_quantile(qm, 0.25).f;
    assert(q25 < -8e307 && q25 > -1e308);
    df_col_free(qm);

    /* Subnormal std / sqrt accuracy. */
    double *sub = df_series("x", double, 0.0, 1e-161);
    double sd = df_col_std(sub).f;
    assert(sd > 6.9e-162 && sd < 7.2e-162); /* variance is subnormal: few bits */
    df_col_free(sub);

    /* df_rank leaves NaN rows null. */
    double nan = zero / zero;
    df_t *rnk = df_from(df_series("x", double, 10.0, nan, 20.0, nan, DF_NULL));
    assert(df_window(rnk, "r", df_rank("x", DF_ASC), NULL));
    int64_t *rc = df_col(rnk, "r", int64_t);
    assert(!df_is_null(rc, 0) && rc[0] == 1);
    assert(df_is_null(rc, 1));
    assert(!df_is_null(rc, 2) && rc[2] == 2);
    assert(df_is_null(rc, 3) && df_is_null(rc, 4));
    df_free(rnk);
}

/* Bug regressions: df_csv.c and df_stream.c. */
static void test_csv_stream_regressions(void)
{
    /* NaN target in df__keep_where matches 0 rows. */
    double zero = 0.0, nan = zero / zero;
    df_cmp cmps[] = { DF_EQ, DF_NE, DF_LT, DF_LE, DF_GT, DF_GE };
    for (size_t c = 0; c < sizeof(cmps) / sizeof(*cmps); c++) {
        df_t *df = df_from(df_series("x", double, 1.0, 2.0, nan, DF_NULL));
        assert(keep_where(df, df_when("x", cmps[c], nan)));
        assert(df_nrows(df) == 0);
        df_free(df);
    }

    /* Parquet max_rows + where counts pruned row groups against max_rows. */
    df_t *pq = df_read_parquet_opts("tests/data/groups.parquet",
        .max_rows = 20, .where = DF_WHERE(df_when("n", DF_GE, 80)));
    assert(pq && df_nrows(pq) == 0);
    df_free(pq);

    /* Invalid where is rejected even on header-only CSV and fully pruned Parquet. */
    assert(!df_read_csv_mem_opts("a,b\n", 4,
        .where = DF_WHERE(df_when("missing", DF_GT, 0))));
    assert(!df_read_csv_mem_opts("a,b\n", 4,
        .where = DF_WHERE(df_when_text("a", DF_EQ, "x")),
        .types = DF_TYPES({ "a", DF_CSV_INT })));
    assert(!df_read_parquet_opts("tests/data/groups.parquet",
        .where = DF_WHERE(df_when("n", DF_GT, 999999), df_when("missing", DF_GT, 0))));
    assert(!df_read_parquet_opts("tests/data/groups.parquet",
        .where = DF_WHERE(df_when("n", DF_GT, 999999), df_when("s", DF_EQ, 1))));

    /* df_write_csv_opts quotes datetimes / dates / numbers containing custom delimiters. */
    df_datetime *dt = df_series("ts", df_datetime, df_datetime_from_unix(1705321800LL));
    df_t *wdf = df_from(dt, df_series("n", int64_t, -5), df_series("f", double, 1.5));
    char delims[] = { ' ', '-', '.' };
    for (size_t i = 0; i < sizeof(delims); i++) {
        assert(df_write_csv_opts(wdf, "build_test_delim.csv", .delim = delims[i]));
        df_t *back = df_read_csv_opts("build_test_delim.csv", .delim = delims[i], .infer_quoted = true);
        assert(back && df_nrows(back) == 1);
        assert(strcmp(df_col(back, "ts", char *)[0], "2024-01-15 12:30:00") == 0);
        assert(df_col(back, "n", int64_t)[0] == -5);
        assert(df_col(back, "f", double)[0] == 1.5);
        df_free(back);
    }
    remove("build_test_delim.csv");
    df_free(wdf);

    /* df__fast_f64 does not clamp 100k fractional zeros + huge exponent into a small finite. */
    size_t zlen = 100000;
    char *huge = (char *)malloc(zlen + 32);
    assert(huge);
    memcpy(huge, "v\n0.", 4);
    memset(huge + 4, '0', zlen);
    memcpy(huge + 4 + zlen, "1e1000000\n", 10);
    df_t *hdf = df_read_csv_mem(huge, 4 + zlen + 10);
    assert(hdf && df_col_type(hdf, 0) == DF_T_STR);
    df_free(hdf);
    free(huge);

    /* Multi-chunk CSV with where preserves duplicate unnamed columns across 65536 rows. */
    size_t nrows = 65540;
    size_t cap = nrows * 24 + 16;
    char *big = (char *)malloc(cap);
    assert(big);
    size_t pos = (size_t)snprintf(big, cap, "x,,\n");
    for (size_t i = 0; i < nrows; i++)
        pos += (size_t)snprintf(big + pos, cap - pos, "%zu,%zu,%zu\n", i, i + 1000000, i + 2000000);
    df_t *bdf = df_read_csv_mem_opts(big, pos,
        .where = DF_WHERE(df_when("x", DF_GE, 0)));
    assert(bdf && df_nrows(bdf) == nrows);
    assert(df_col_at(bdf, 1, int64_t)[65536] == 1065536);
    assert(df_col_at(bdf, 2, int64_t)[65536] == 2065536);
    df_free(bdf);
    free(big);
}

/* Minimal Parquet byte builder for security & spec regression tests. */
typedef struct { uint8_t *p; size_t n, cap; } pqb_t;

static void pqb_put(pqb_t *b, const void *src, size_t len)
{
    if (b->n + len > b->cap) {
        size_t c = b->cap ? b->cap : 256;
        while (c < b->n + len) c *= 2;
        b->p = (uint8_t *)realloc(b->p, c);
        assert(b->p);
        b->cap = c;
    }
    if (len) memcpy(b->p + b->n, src, len);
    b->n += len;
}

static void pqb_u8(pqb_t *b, uint8_t x) { pqb_put(b, &x, 1); }

static void pqb_le32(pqb_t *b, uint32_t v)
{
    uint8_t t[4] = { (uint8_t)v, (uint8_t)(v >> 8), (uint8_t)(v >> 16), (uint8_t)(v >> 24) };
    pqb_put(b, t, 4);
}

static void pqb_var(pqb_t *b, uint64_t v)
{
    for (;;) {
        uint8_t byte = (uint8_t)(v & 0x7F);
        v >>= 7;
        pqb_u8(b, v ? (uint8_t)(byte | 0x80) : byte);
        if (!v) break;
    }
}

static void pqb_zz(pqb_t *b, int64_t v)
{
    uint64_t u = ((uint64_t)v << 1) ^ (uint64_t)(v < 0 ? ~0ULL : 0ULL);
    pqb_var(b, u);
}

static void pqb_fh(pqb_t *b, int *last, int id, int ty)
{
    int d = id - *last;
    if (d > 0 && d <= 15) pqb_u8(b, (uint8_t)((d << 4) | ty));
    else { pqb_u8(b, (uint8_t)ty); pqb_zz(b, id); }
    *last = id;
}

static void pqb_i32(pqb_t *b, int *l, int id, int64_t v) { pqb_fh(b, l, id, 5); pqb_zz(b, v); }
static void pqb_i64(pqb_t *b, int *l, int id, int64_t v) { pqb_fh(b, l, id, 6); pqb_zz(b, v); }
static void pqb_str(pqb_t *b, int *l, int id, const char *s)
{
    size_t n = strlen(s);
    pqb_fh(b, l, id, 8);
    pqb_var(b, n);
    pqb_put(b, s, n);
}
static void pqb_st(pqb_t *b, int *l, int id, const pqb_t *in)
{
    pqb_fh(b, l, id, 12);
    pqb_put(b, in->p, in->n);
}
static void pqb_lh(pqb_t *b, int *l, int id, int et, size_t n)
{
    pqb_fh(b, l, id, 9);
    if (n < 15) pqb_u8(b, (uint8_t)((n << 4) | et));
    else { pqb_u8(b, (uint8_t)(0xF0 | et)); pqb_var(b, n); }
}

static pqb_t pqb_wrap(const pqb_t *body, const pqb_t *foot)
{
    pqb_t f = {0};
    pqb_put(&f, body->p, body->n);
    pqb_put(&f, foot->p, foot->n);
    pqb_le32(&f, (uint32_t)foot->n);
    pqb_put(&f, "PAR1", 4);
    return f;
}

static pqb_t pqb_schema_el(const char *name, int type, int rep, int nch, int tlen,
                           int ctype, int scale, int prec)
{
    pqb_t s = {0};
    int l = 0;
    if (type >= 0) pqb_i32(&s, &l, 1, type);
    if (tlen > 0) pqb_i32(&s, &l, 2, tlen);
    if (rep >= 0) pqb_i32(&s, &l, 3, rep);
    pqb_str(&s, &l, 4, name);
    if (nch >= 0) pqb_i32(&s, &l, 5, nch);
    if (ctype >= 0) pqb_i32(&s, &l, 6, ctype);
    if (scale != -999) pqb_i32(&s, &l, 7, scale);
    if (prec >= 0) pqb_i32(&s, &l, 8, prec);
    pqb_u8(&s, 0);
    return s;
}

static pqb_t pqb_col_chunk(int type, int codec, int64_t nvals, int64_t comp, int64_t off,
                           int64_t dict_off)
{
    pqb_t cm = {0}, cc = {0};
    int l = 0;
    pqb_i32(&cm, &l, 1, type);
    pqb_i32(&cm, &l, 4, codec);
    pqb_i64(&cm, &l, 5, nvals);
    pqb_i64(&cm, &l, 7, comp);
    pqb_i64(&cm, &l, 9, off);
    if (dict_off > 0) pqb_i64(&cm, &l, 11, dict_off);
    pqb_u8(&cm, 0);
    l = 0;
    pqb_st(&cc, &l, 3, &cm);
    pqb_u8(&cc, 0);
    free(cm.p);
    return cc;
}

static pqb_t pqb_data_page(int64_t full, int64_t comp, int64_t nvals, int enc,
                           const void *payload, size_t plen)
{
    pqb_t dp = {0}, ph = {0};
    int l = 0;
    pqb_i32(&dp, &l, 1, nvals);
    pqb_i32(&dp, &l, 2, enc);
    pqb_i32(&dp, &l, 3, 3);
    pqb_i32(&dp, &l, 4, 3);
    pqb_u8(&dp, 0);
    l = 0;
    pqb_i32(&ph, &l, 1, 0);
    pqb_i32(&ph, &l, 2, full);
    pqb_i32(&ph, &l, 3, comp);
    pqb_st(&ph, &l, 5, &dp);
    pqb_u8(&ph, 0);
    pqb_put(&ph, payload, plen);
    free(dp.p);
    return ph;
}

static pqb_t pqb_dict_page(int64_t full, int64_t comp, int64_t nvals,
                           const void *payload, size_t plen)
{
    pqb_t dh = {0}, ph = {0};
    int l = 0;
    pqb_i32(&dh, &l, 1, nvals);
    pqb_i32(&dh, &l, 2, 0);
    pqb_u8(&dh, 0);
    l = 0;
    pqb_i32(&ph, &l, 1, 2);
    pqb_i32(&ph, &l, 2, full);
    pqb_i32(&ph, &l, 3, comp);
    pqb_st(&ph, &l, 7, &dh);
    pqb_u8(&ph, 0);
    pqb_put(&ph, payload, plen);
    free(dh.p);
    return ph;
}

static pqb_t pqb_single_col_file(const pqb_t *pages, const pqb_t *col_el, int type, int codec,
                                 int64_t rg_rows, int64_t chunk_nvals, int64_t dict_off)
{
    pqb_t body = {0}, root = pqb_schema_el("r", -1, -1, 1, 0, -1, -999, -1);
    pqb_put(&body, "PAR1", 4);
    pqb_put(&body, pages->p, pages->n);
    pqb_t cc = pqb_col_chunk(type, codec, chunk_nvals, (int64_t)pages->n, 4, dict_off);
    pqb_t rg = {0}, foot = {0};
    int l = 0;
    pqb_lh(&rg, &l, 1, 12, 1);
    pqb_put(&rg, cc.p, cc.n);
    pqb_i64(&rg, &l, 3, rg_rows);
    pqb_u8(&rg, 0);
    l = 0;
    pqb_i32(&foot, &l, 1, 1);
    pqb_lh(&foot, &l, 2, 12, 2);
    pqb_put(&foot, root.p, root.n);
    pqb_put(&foot, col_el->p, col_el->n);
    pqb_i64(&foot, &l, 3, rg_rows);
    pqb_lh(&foot, &l, 4, 12, 1);
    pqb_put(&foot, rg.p, rg.n);
    pqb_u8(&foot, 0);
    pqb_t file = pqb_wrap(&body, &foot);
    free(body.p); free(root.p); free(cc.p); free(rg.p); free(foot.p);
    return file;
}

/* Bug regressions: all 12 Parquet security & correctness fixes. */
static void test_parquet_security_regressions(void)
{
    df_parquet_opts no_opts = {0};

    /* 1. Levels 64-bit integer wrap in df__pq_values_page. */
    {
        uint8_t pl[7] = { 3, 0, 0, 0, 0xA0, 0x1F, 0x00 };
        pqb_t pg = pqb_data_page(7, 7, ((int64_t)1 << 62) + 1, 0, pl, sizeof(pl));
        pqb_t el = pqb_schema_el("x", 1, 1, -1, 0, -1, -999, -1);
        pqb_t f = pqb_single_col_file(&pg, &el, 1, 0, 1, ((int64_t)1 << 62) + 1, 0);
        assert(!df_read_parquet_mem(f.p, f.n, no_opts));
        free(pg.p); free(el.p); free(f.p);
    }

    /* 2. Dict 64-bit integer wrap in df__pq_dict_page. */
    {
        uint8_t pl[16] = {0};
        pqb_t pg = pqb_dict_page(INT64_MAX, 16, ((int64_t)1 << 61) + 1, pl, sizeof(pl));
        pqb_t el = pqb_schema_el("s", 6, 0, -1, 0, -1, -999, -1);
        pqb_t f = pqb_single_col_file(&pg, &el, 6, 0, 1, 1, 4);
        assert(!df_read_parquet_mem(f.p, f.n, no_opts));
        free(pg.p); free(el.p); free(f.p);
    }

    /* 3a. Valid 2-row-group dict + PLAIN string column with unused dict entry (no UAF). */
    {
        pqb_t body = {0}, d1_pl = {0}, dp1_pl = {0}, dp2_pl = {0};
        pqb_put(&body, "PAR1", 4);
        pqb_le32(&d1_pl, 4); pqb_put(&d1_pl, "used", 4);
        pqb_le32(&d1_pl, 6); pqb_put(&d1_pl, "unused", 6);
        pqb_t d1 = pqb_dict_page((int64_t)d1_pl.n, (int64_t)d1_pl.n, 2, d1_pl.p, d1_pl.n);
        uint8_t idx_pl[3] = { 1, 2, 0 };
        pqb_t p1 = pqb_data_page(3, 3, 1, 8, idx_pl, sizeof(idx_pl));
        size_t rg0_off = body.n;
        pqb_put(&body, d1.p, d1.n);
        pqb_put(&body, p1.p, p1.n);
        size_t rg0_sz = body.n - rg0_off;

        pqb_le32(&dp2_pl, 6); pqb_put(&dp2_pl, "unused", 6);
        pqb_t p2 = pqb_data_page((int64_t)dp2_pl.n, (int64_t)dp2_pl.n, 1, 0, dp2_pl.p, dp2_pl.n);
        size_t rg1_off = body.n;
        pqb_put(&body, p2.p, p2.n);
        size_t rg1_sz = body.n - rg1_off;

        pqb_t root = pqb_schema_el("r", -1, -1, 1, 0, -1, -999, -1);
        pqb_t col = pqb_schema_el("s", 6, 0, -1, 0, 0, -999, -1);
        pqb_t cc0 = pqb_col_chunk(6, 0, 1, (int64_t)rg0_sz, (int64_t)(rg0_off + d1.n),
                                  (int64_t)rg0_off);
        pqb_t cc1 = pqb_col_chunk(6, 0, 1, (int64_t)rg1_sz, (int64_t)rg1_off, 0);
        pqb_t rg0 = {0}, rg1 = {0}, foot = {0};
        int l = 0;
        pqb_lh(&rg0, &l, 1, 12, 1); pqb_put(&rg0, cc0.p, cc0.n); pqb_i64(&rg0, &l, 3, 1);
        pqb_u8(&rg0, 0);
        l = 0;
        pqb_lh(&rg1, &l, 1, 12, 1); pqb_put(&rg1, cc1.p, cc1.n); pqb_i64(&rg1, &l, 3, 1);
        pqb_u8(&rg1, 0);
        l = 0;
        pqb_i32(&foot, &l, 1, 1);
        pqb_lh(&foot, &l, 2, 12, 2); pqb_put(&foot, root.p, root.n); pqb_put(&foot, col.p, col.n);
        pqb_i64(&foot, &l, 3, 2);
        pqb_lh(&foot, &l, 4, 12, 2); pqb_put(&foot, rg0.p, rg0.n); pqb_put(&foot, rg1.p, rg1.n);
        pqb_u8(&foot, 0);
        pqb_t f = pqb_wrap(&body, &foot);
        df_t *df = df_read_parquet_mem(f.p, f.n, no_opts);
        assert(df && df_nrows(df) == 2);
        assert(strcmp(df_col(df, "s", char *)[0], "used") == 0);
        assert(strcmp(df_col(df, "s", char *)[1], "unused") == 0);
        df_free(df);
        free(body.p); free(d1_pl.p); free(dp1_pl.p); free(dp2_pl.p);
        free(d1.p); free(p1.p); free(p2.p); free(root.p); free(col.p);
        free(cc0.p); free(cc1.p); free(rg0.p); free(rg1.p); free(foot.p); free(f.p);
    }

    /* 3b. Duplicate dictionary page rejected cleanly. */
    {
        pqb_t dpl = {0}, pages = {0};
        pqb_le32(&dpl, 4); pqb_put(&dpl, "boom", 4);
        pqb_t d1 = pqb_dict_page((int64_t)dpl.n, (int64_t)dpl.n, 1, dpl.p, dpl.n);
        pqb_put(&pages, d1.p, d1.n);
        pqb_put(&pages, d1.p, d1.n);
        pqb_t el = pqb_schema_el("s", 6, 0, -1, 0, -1, -999, -1);
        pqb_t f = pqb_single_col_file(&pages, &el, 6, 0, 1, 1, 4);
        assert(!df_read_parquet_mem(f.p, f.n, no_opts));
        free(dpl.p); free(d1.p); free(pages.p); free(el.p); free(f.p);
    }

    /* 4. df__pq_reserve never loops infinitely on n > SIZE_MAX / 2. */
    {
        df__pq_buf buf = {0};
        fail_after = 0;   /* the allocator refuses, so ASan never sees a huge request */
        assert(!df__pq_reserve(&buf, SIZE_MAX / 2 + 5));
        assert(!df__pq_reserve(&buf, SIZE_MAX));
        fail_after = -1;
    }

    /* 5. Snappy 2 GiB bomb and uncompressed dict 8 GiB bomb rejected without large alloc. */
    {
        uint8_t sn[1] = { 0x00 };
        pqb_t pg = pqb_data_page((int64_t)1 << 30, 1, 1, 0, sn, 1);
        pqb_t el = pqb_schema_el("x", 1, 0, -1, 0, -1, -999, -1);
        pqb_t f = pqb_single_col_file(&pg, &el, 1, 1, 1, 1, 0);
        assert(!df_read_parquet_mem(f.p, f.n, no_opts));
        free(pg.p); free(el.p); free(f.p);

        pqb_t dp = pqb_dict_page((int64_t)1 << 30, 0, (int64_t)1 << 30, "", 0);
        pqb_t el2 = pqb_schema_el("s", 6, 0, -1, 0, -1, -999, -1);
        pqb_t f2 = pqb_single_col_file(&dp, &el2, 6, 0, 1, 1, 4);
        assert(!df_read_parquet_mem(f2.p, f2.n, no_opts));
        free(dp.p); free(el2.p); free(f2.p);
    }

    /* 6. Thrift MAP with bool values: valid unknown map parses, crafted bool->bool fails. */
    {
        pqb_t body = {0}, root = pqb_schema_el("r", -1, -1, 1, 0, -1, -999, -1);
        pqb_t el = pqb_schema_el("x", 1, 0, -1, 0, -1, -999, -1);
        uint8_t pl[4] = { 42, 0, 0, 0 };
        pqb_t pg = pqb_data_page(4, 4, 1, 0, pl, 4);
        pqb_put(&body, "PAR1", 4); pqb_put(&body, pg.p, pg.n);
        pqb_t cc = pqb_col_chunk(1, 0, 1, (int64_t)pg.n, 4, 0);
        pqb_t rg = {0}, foot = {0};
        int l = 0;
        pqb_lh(&rg, &l, 1, 12, 1); pqb_put(&rg, cc.p, cc.n); pqb_i64(&rg, &l, 3, 1);
        pqb_u8(&rg, 0);
        l = 0;
        pqb_i32(&foot, &l, 1, 1);
        pqb_lh(&foot, &l, 2, 12, 2); pqb_put(&foot, root.p, root.n); pqb_put(&foot, el.p, el.n);
        pqb_i64(&foot, &l, 3, 1);
        pqb_lh(&foot, &l, 4, 12, 1); pqb_put(&foot, rg.p, rg.n);
        /* Unknown field id 99: map<i32, bool> with 1 entry (key=7, val=true). */
        pqb_fh(&foot, &l, 99, 11);
        pqb_var(&foot, 1);
        pqb_u8(&foot, (uint8_t)((5 << 4) | 1));
        pqb_zz(&foot, 7);
        pqb_u8(&foot, 1);
        pqb_u8(&foot, 0);
        pqb_t f = pqb_wrap(&body, &foot);
        df_t *df = df_read_parquet_mem(f.p, f.n, no_opts);
        assert(df && df_nrows(df) == 1 && df_col(df, "x", int32_t)[0] == 42);
        df_free(df);
        free(body.p); free(root.p); free(el.p); free(pg.p); free(cc.p);
        free(rg.p); free(foot.p); free(f.p);
    }

    /* 7. Bit-packed truncated run rejected; valid w=0 groups=2 run loads cleanly. */
    {
        uint8_t dpl[4] = { 7, 0, 0, 0 };
        pqb_t d1 = pqb_dict_page(4, 4, 1, dpl, 4);
        /* Truncated w=8 bit-packed run (groups=2 needs 16 bytes, only 1 given). */
        uint8_t bad_idx[3] = { 8, 5, 0 };
        pqb_t bp = pqb_data_page(3, 3, 16, 8, bad_idx, 3);
        pqb_t pages = {0};
        pqb_put(&pages, d1.p, d1.n); pqb_put(&pages, bp.p, bp.n);
        pqb_t el = pqb_schema_el("x", 1, 0, -1, 0, -1, -999, -1);
        pqb_t f = pqb_single_col_file(&pages, &el, 1, 0, 16, 16, 4);
        assert(!df_read_parquet_mem(f.p, f.n, no_opts));
        free(bp.p); free(pages.p); free(f.p);

        /* Valid w=0 bit-packed run with groups=2 (16 values, 0 payload bytes). */
        uint8_t ok_idx[2] = { 0, 5 };
        pqb_t gp = pqb_data_page(2, 2, 16, 8, ok_idx, 2);
        pqb_t pages2 = {0};
        pqb_put(&pages2, d1.p, d1.n); pqb_put(&pages2, gp.p, gp.n);
        pqb_t f2 = pqb_single_col_file(&pages2, &el, 1, 0, 16, 16, 4);
        df_t *df = df_read_parquet_mem(f2.p, f2.n, no_opts);
        assert(df && df_nrows(df) == 16 && df_col(df, "x", int32_t)[15] == 7);
        df_free(df);
        free(d1.p); free(gp.p); free(pages2.p); free(el.p); free(f2.p);
    }

    /* 8. Truncated DELTA_BINARY_PACKED miniblock rejected. */
    {
        pqb_t dpl = {0};
        pqb_var(&dpl, 128); pqb_var(&dpl, 4); pqb_var(&dpl, 10); pqb_zz(&dpl, 100);
        pqb_zz(&dpl, 5);
        uint8_t ws[4] = { 8, 8, 8, 8 };
        pqb_put(&dpl, ws, 4); /* 0 bytes of delta payload! */
        pqb_t pg = pqb_data_page((int64_t)dpl.n, (int64_t)dpl.n, 10, 5, dpl.p, dpl.n);
        pqb_t el = pqb_schema_el("x", 1, 0, -1, 0, -1, -999, -1);
        pqb_t f = pqb_single_col_file(&pg, &el, 1, 0, 10, 10, 0);
        assert(!df_read_parquet_mem(f.p, f.n, no_opts));
        free(dpl.p); free(pg.p); free(el.p); free(f.p);
    }

    /* 9. DECIMAL(38, 35) reads accurately; negative and >308 scales rejected. */
    {
        /* Integer 123 scaled by 10^35 = 1.23e-33. */
        uint8_t dec[16] = { 0,0,0,0, 0,0,0,0, 0,0,0,0, 0,0,0,123 };
        pqb_t pg = pqb_data_page(16, 16, 1, 0, dec, 16);
        pqb_t el = pqb_schema_el("d", 7, 0, -1, 16, 5, 35, 38);
        pqb_t f = pqb_single_col_file(&pg, &el, 7, 0, 1, 1, 0);
        df_t *df = df_read_parquet_mem(f.p, f.n, no_opts);
        assert(df && df_nrows(df) == 1);
        double got = df_col(df, "d", double)[0];
        assert(got > 1.229e-33 && got < 1.231e-33);
        df_free(df);
        free(el.p); free(f.p);

        el = pqb_schema_el("d", 7, 0, -1, 16, 5, -1, 38);
        f = pqb_single_col_file(&pg, &el, 7, 0, 1, 1, 0);
        assert(!df_read_parquet_mem(f.p, f.n, no_opts));
        free(el.p); free(f.p);

        el = pqb_schema_el("d", 7, 0, -1, 16, 5, 309, 38);
        f = pqb_single_col_file(&pg, &el, 7, 0, 1, 1, 0);
        assert(!df_read_parquet_mem(f.p, f.n, no_opts));
        free(pg.p); free(el.p); free(f.p);
    }

    /* 10. Empty struct column loads when excluded via usecols. */
    {
        pqb_t body = {0}, root = pqb_schema_el("r", -1, -1, 2, 0, -1, -999, -1);
        pqb_t es = pqb_schema_el("empty", -1, 1, 0, 0, -1, -999, -1);
        pqb_t el = pqb_schema_el("x", 1, 0, -1, 0, -1, -999, -1);
        uint8_t pl[4] = { 99, 0, 0, 0 };
        pqb_t pg = pqb_data_page(4, 4, 1, 0, pl, 4);
        pqb_put(&body, "PAR1", 4); pqb_put(&body, pg.p, pg.n);
        pqb_t cc = pqb_col_chunk(1, 0, 1, (int64_t)pg.n, 4, 0);
        pqb_t rg = {0}, foot = {0};
        int l = 0;
        pqb_lh(&rg, &l, 1, 12, 1); pqb_put(&rg, cc.p, cc.n); pqb_i64(&rg, &l, 3, 1);
        pqb_u8(&rg, 0);
        l = 0;
        pqb_i32(&foot, &l, 1, 1);
        pqb_lh(&foot, &l, 2, 12, 3);
        pqb_put(&foot, root.p, root.n); pqb_put(&foot, es.p, es.n); pqb_put(&foot, el.p, el.n);
        pqb_i64(&foot, &l, 3, 1);
        pqb_lh(&foot, &l, 4, 12, 1); pqb_put(&foot, rg.p, rg.n);
        pqb_u8(&foot, 0);
        pqb_t f = pqb_wrap(&body, &foot);
        df_t *df = df_read_parquet_mem(f.p, f.n, (df_parquet_opts){
            .usecols = DF_COLS("x")
        });
        assert(df && df_nrows(df) == 1 && df_col(df, "x", int32_t)[0] == 99);
        df_free(df);
        free(body.p); free(root.p); free(es.p); free(el.p);
        free(pg.p); free(cc.p); free(rg.p); free(foot.p); free(f.p);
    }

    /* 11. 64-bit unsigned wraparound in f->nrows accumulation rejected. */
    {
        pqb_t body = {0}, root = pqb_schema_el("r", -1, -1, 0, 0, -1, -999, -1);
        pqb_put(&body, "PAR1", 4);
        int64_t counts[3] = { 0x6000000000000000LL, 0x6000000000000000LL, 0x4000000000000000LL };
        pqb_t foot = {0};
        int l = 0;
        pqb_i32(&foot, &l, 1, 1);
        pqb_lh(&foot, &l, 2, 12, 1); pqb_put(&foot, root.p, root.n);
        pqb_i64(&foot, &l, 3, 0);
        pqb_lh(&foot, &l, 4, 12, 3);
        for (int i = 0; i < 3; i++) {
            pqb_t rg = {0};
            int rl = 0;
            pqb_lh(&rg, &rl, 1, 12, 0);
            pqb_i64(&rg, &rl, 3, counts[i]);
            pqb_u8(&rg, 0);
            pqb_put(&foot, rg.p, rg.n);
            free(rg.p);
        }
        pqb_u8(&foot, 0);
        pqb_t f = pqb_wrap(&body, &foot);
        assert(!df_read_parquet_mem(f.p, f.n, no_opts) && strstr(df_error(), "too many rows"));
        free(body.p); free(root.p); free(foot.p); free(f.p);
    }

    /* 12. Truncated RLE boolean page reports bad RLE booleans, not out of memory. */
    {
        uint8_t pl[2] = { 0, 0 };
        pqb_t pg = pqb_data_page(2, 2, 1, 3, pl, 2);
        pqb_t el = pqb_schema_el("b", 0, 0, -1, 0, -1, -999, -1);
        pqb_t f = pqb_single_col_file(&pg, &el, 0, 0, 1, 1, 0);
        assert(!df_read_parquet_mem(f.p, f.n, no_opts));
        assert(strstr(df_error(), "RLE") && !strstr(df_error(), "out of memory"));
        free(pg.p); free(el.p); free(f.p);
    }
}

/* Dates are 4 bytes and datetimes keep microseconds, in every operation. */
static void test_time_types(void)
{
    /* Parquet times in milliseconds, microseconds and nanoseconds, and a date. */
    df_t *df = df_read_parquet("tests/data/times.parquet");
    assert(df && df_nrows(df) == 40);
    assert(df_col_type(df, 0) == DF_T_DATETIME && df_col_type(df, 3) == DF_T_DATE);
    df_datetime *ms = df_col(df, "ms", df_datetime), *us = df_col(df, "us", df_datetime);
    df_datetime *ns = df_col(df, "ns", df_datetime);
    df_date *d = df_col(df, "d", df_date);
    for (size_t i = 0; i < 40; i++) {
        if (i % 7 == 6) {
            assert(df_is_null(ms, i) && df_is_null(us, i) && df_is_null(ns, i) && df_is_null(d, i));
            continue;
        }
        assert(ms[i].us == -1000 + (int64_t)i * 3600000000LL);        /* before 1970 too */
        assert(us[i].us == -543 + (int64_t)i * 3600000000LL && ns[i].us == us[i].us);
        assert(d[i].days == -31 + 3 * (int32_t)i);
    }
    char *shown = print_to_string(df);
    assert(strstr(shown, "1969-12-31 23:59:59.999") && strstr(shown, "1969-12-31 23:59:59.999457"));
    assert(strstr(shown, "1969-12-01") && df_year(d[0]) == 1969);

    /* A condition on a date skips the row groups that cannot match. */
    df_chunks *it = df_chunks_parquet("tests/data/times.parquet", (df_parquet_opts){
        .where = DF_WHERE(df_when_date("d", DF_GE, df_date_ymd(1970, 3, 1))) });
    size_t rows = 0;
    for (df_t *part; (part = df_chunks_next(it)); df_free(part)) {
        assert(df_col_type(part, 3) == DF_T_DATE);
        for (size_t i = 0; i < df_nrows(part); i++, rows++)
            assert(df_col(part, "d", df_date)[i].days >= 59);
    }
    assert(df_chunks_ok(it) && rows == 9 && df_chunks_skipped(it) == 3);
    df_chunks_close(it);

    it = df_chunks_parquet("tests/data/times.parquet", (df_parquet_opts){
        .where = DF_WHERE(df_when_datetime("ms", DF_GT,
                                           ((df_datetime){ -1000 + 29 * 3600000000LL }))) });
    rows = 0;
    for (df_t *part; (part = df_chunks_next(it)); df_free(part))
        rows += df_nrows(part);
    assert(df_chunks_ok(it) && rows == 9 && df_chunks_skipped(it) == 3);
    df_chunks_close(it);

    /* The wrong kind of condition names the right one. */
    assert(!keep_where(df, df_when("d", DF_GE, 1)) && strstr(df_error(), "df_when_date"));
    assert(!keep_where(df, df_when_date("ms", DF_GE, df_date_ymd(1970, 1, 1)))
           && strstr(df_error(), "df_when_datetime"));
    assert(!keep_where(df, df_when_text("d", DF_EQ, "1970-01-01")));
    assert(!df_read_parquet_opts("tests/data/times.parquet",
        .where = DF_WHERE(df_when("d", DF_GE, 1))) && strstr(df_error(), "df_when_date"));
    df_free(df);

    /* A time that does not fit in microseconds is an error, not a wrong value. */
    assert(!df_read_parquet("tests/data/times_huge.parquet") && strstr(df_error(), "out of range"));

    /* A date column through the operations. */
    df_t *a = df_from(df_series("k", char *, "a", "a", "b", "b", "a"),
                      df_series("d", df_date, df_date_ymd(2026, 3, 1), df_date_ymd(2026, 1, 5),
                                df_date_ymd(2025, 12, 31), df_date_ymd(1969, 12, 31),
                                df_date_ymd(2026, 1, 5)),
                      df_series("n", int, 1, 2, 3, 4, 5));
    df_date *dd = df_col(a, "d", df_date);
    assert(a && dd);
    df_t *by = df_clone(a);
    assert(df_sort(by, "d", DF_ASC) && df_col(by, "n", int)[0] == 4 && df_col(by, "n", int)[4] == 1);
    assert(df_sort(by, "d", DF_DESC) && df_col(by, "n", int)[0] == 1);
    assert(df_top(by, "d", 2, DF_ASC) && df_nrows(by) == 2 && df_col(by, "d", df_date)[0].days == -1);
    df_free(by);

    df_t *g = df_summarize(a, DF_COLS("d"), df_count("rows"), df_sum("n", "total"));
    assert(g && df_nrows(g) == 4 && df_col_type(g, 0) == DF_T_DATE);
    assert(df_col(g, "total", int64_t)[0] == 1 && df_col(g, "total", int64_t)[1] == 7);  /* 2+5 */
    assert(df_col(g, "rows", int64_t)[1] == 2 && df_col(g, "d", df_date)[3].days == -1);
    df_free(g);
    g = df_summarize(a, DF_COLS("k"), df_min("d", "first"), df_max("d", "last"));
    assert(g && df_col_type(g, 1) == DF_T_DATE && df_col(g, "first", df_date)[0].days
           == df_date_ymd(2026, 1, 5).days && df_col(g, "last", df_date)[1].days
           == df_date_ymd(2025, 12, 31).days);
    df_free(g);

    df_t *r = df_from(df_series("d", df_date, df_date_ymd(2026, 1, 5), df_date_ymd(1969, 12, 31)),
                      df_series("what", char *, "x", "y"));
    df_t *j = df_join(a, r, "d", DF_JOIN_INNER);
    assert(j && df_nrows(j) == 3 && df_col_type(j, 0) == DF_T_STR && df_col(j, "d", df_date));
    df_free(j);
    df_free(r);

    assert(df_window(a, "first", df_cummin("d"), DF_COLS("k")));
    assert(df_window(a, "latest", df_cummax("d"), DF_COLS("k")));
    assert(df_window(a, "before", df_lag("d", 1), DF_COLS("k")));
    assert(df_window(a, "low", df_group_min("d"), DF_COLS("k")));
    assert(df_window(a, "high", df_group_max("d"), DF_COLS("k")));
    assert(df_col_type(a, 3) == DF_T_DATE && df_col_type(a, 4) == DF_T_DATE);
    assert(df_col_type(a, 5) == DF_T_DATE && df_col_type(a, 6) == DF_T_DATE);
    assert(df_col(a, "first", df_date)[1].days == df_date_ymd(2026, 1, 5).days);
    assert(df_col(a, "latest", df_date)[4].days == df_date_ymd(2026, 3, 1).days);
    assert(df_is_null(df_col(a, "before", df_date), 0)
           && df_col(a, "before", df_date)[1].days == df_date_ymd(2026, 3, 1).days);
    assert(df_col(a, "low", df_date)[3].days == -1 && df_col(a, "high", df_date)[2].days == df_date_ymd(2025, 12, 31).days);
    assert(!df_window(a, "bad", df_cumsum("d"), NULL) && strstr(df_error(), "cannot use"));

    /* Conditions on dates, in memory. */
    df_t *k = df_clone(a);
    assert(keep_where(k, df_when_date("d", DF_GE, df_date_ymd(2026, 1, 5)),
                         df_when_date("d", DF_LT, df_date_ymd(2026, 3, 1))) && df_nrows(k) == 2);
    df_free(k);

    /* df_fill_null_from and df_append keep the date type. */
    df_t *n = df_from(df_series("x", df_date, df_date_ymd(2020, 2, 29)),
                      df_series("y", df_date, df_date_ymd(2021, 3, 1)));
    df_date *x = df_col(n, "x", df_date);
    assert(df_ok(n) && x);
    df_set_null(x, 0);
    assert(df_fill_null_from(n, "x", "y") && df_col(n, "x", df_date)[0].days == df_date_ymd(2021, 3, 1).days);
    df_t *m = df_clone(n);
    assert(df_append(n, m) && df_nrows(n) == 2 && df_col_type(n, 0) == DF_T_DATE);
    df_free(m);
    df_free(n);
    df_free(a);

    /* Datetimes keep their fraction in a CSV file, and read back exactly. */
    df_t *t = df_from(df_series("t", df_datetime, df_datetime_from_unix(1705321800),
                                ((df_datetime){ 1705321800123456LL }),
                                ((df_datetime){ 1705321800500000LL }),
                                ((df_datetime){ -1 })));
    const char *path = "build_test_frac.csv";
    assert(df_write_csv(t, path));
    char *text = file_text(path);
    assert(strstr(text, "2024-01-15 12:30:00\n") && strstr(text, "2024-01-15 12:30:00.123456\n")
           && strstr(text, "2024-01-15 12:30:00.5\n") && strstr(text, "1969-12-31 23:59:59.999999\n"));
    assert(df_write_csv(t, path));
    df_t *back = df_read_csv_opts(path, .types = DF_TYPES({"t", DF_CSV_DATETIME}));
    remove(path);
    assert(back && df_col(back, "t", df_datetime)[1].us == 1705321800123456LL
           && df_col(back, "t", df_datetime)[3].us == -1);
    df_free(back);

    /* A date in a CSV file with a condition, in parts and at once, equals the Parquet read. */
    const char *csv = "id,d\n1,2026-01-05\n2,2026-03-01\n3,\n4,2026-02-10\n";
    df_csv_opts typed = { .types = DF_TYPES({"id", DF_CSV_INT}, {"d", DF_CSV_DATE}),
                          .where = DF_WHERE(df_when_date("d", DF_GE, df_date_ymd(2026, 2, 1))) };
    back = df__read_csv_mem_opts(csv, strlen(csv), typed);
    assert(back && df_nrows(back) == 2 && df_col(back, "id", int64_t)[1] == 4);
    df_free(back);
    typed.where = DF_WHERE(df_when("d", DF_GE, 1));
    assert(!df__read_csv_mem_opts(csv, strlen(csv), typed) && strstr(df_error(), "df_when_date"));

    /* Memory runs out at every step. */
    for (long step = 0; step < 60; step++) {
        long blocks = live_blocks;
        fail_after = step;
        df_t *w = df_read_parquet("tests/data/times.parquet");
        df_t *c = df_summarize(w, DF_COLS("d"), df_max("ms", "last"), df_count("n"));
        if (w) df_window(w, "x", df_cummax("d"), NULL);
        fail_after = -1;
        df_free(c);
        df_free(w);
        assert(live_blocks == blocks);
    }
    df_free(t);
}

int main(void)
{
    char version[16];
    snprintf(version, sizeof(version), "%d.%d.%d",
             DF_VERSION_MAJOR, DF_VERSION_MINOR, DF_VERSION_PATCH);
    assert(strcmp(version, DF_VERSION) == 0);

    test_basic();
    test_set_null();
    test_df_null_text();
    test_print_unsigned();
    test_print_large_float();
    test_filter_out_of_memory();
    test_series_out_of_memory();
    test_push_null_out_of_memory();
    test_push_strings();
    test_add_series();
    test_df_ok();
    test_df_shrink();
    test_col_types();
    test_push_refused();
    test_add_void_pointer();
    test_failure_leaks();
    test_col_free_once();
    test_const_void_and_null_strings();
    test_slice_and_rename();
    test_null_ops();
    test_select_drop_clone();
    test_sort();
    test_csv();
    test_stats_and_describe();
    test_groupby();
    test_join();
    test_csv_round_trip_keeps_data();
    test_csv_rejects_bad_input();
    test_csv_numbers();
    test_nan_is_missing_in_stats();
    test_hidden_df_null_is_refused();
    test_duplicate_names_are_refused();
    test_join_integer_widths();
    test_set();
    test_error_messages();
    test_print_small_float();
    test_fill_null_refuses_df_null();
    test_csv_binary_input();
    test_csv_options();
    test_csv_bool_and_time();
    test_csv_bool_words();
    test_csv_text_fast_path();
    test_chunks_bool_words();
    test_summarize_and_keys();
    test_exact_integers();
    test_string_tools();
    test_print_newlines();
    test_dates_stay_dates();
    test_time_zones_and_fractions();
    test_csv_option_checks();
    test_equal_strings_share_memory();
    test_empty_name_and_missing_table();
    test_derive();
    test_date_parts();
    test_median();
    test_parquet();
    test_csv_one_pass();
    test_macro_hygiene();
    test_sort_structs_and_oom();
    test_csv_number_fast_path();
    test_every_failure_has_a_message();
    test_join_kinds();
    test_top();
    test_append();
    test_csv_narrow_types();
    test_window();
    test_where_and_chunks();
    test_write_options();
    test_bad_as_null();
    test_replace_fill_round();
    test_nunique_share_and_types();
    test_error_of();
    test_require_format_nunique();
    test_time_types();
    test_core_regressions();
    test_ops_print_regressions();
    test_agg_window_regressions();
    test_csv_stream_regressions();
    test_parquet_security_regressions();
    assert(live_blocks == 0);
    assert(live_blocks == 0);

    printf("\nAll tests passed!\n");
    return 0;
}
