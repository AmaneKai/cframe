/*
 * With DF_THREADS, sorting and Parquet reading must give the same results as on
 * one thread. A threshold of one row sends even small tables to the threads.
 *
 *     make test-threads
 */
#define DF_THREADS
#define DF_PARALLEL_MIN_ROWS 1
#define DF_IMPLEMENTATION
#include "df.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void assert_same(const df_t *a, const df_t *b)
{
    assert(a->ncols == b->ncols && df_nrows(a) == df_nrows(b));
    for (size_t c = 0; c < a->ncols; c++) {
        const void *x = a->cols[c], *y = b->cols[c];
        const df_col_hdr *h = df__hdr(x);
        assert(h->type == df__hdr(y)->type);
        for (size_t r = 0; r < df_nrows(a); r++) {
            assert(df_is_null(x, r) == df_is_null(y, r));
            if (df_is_null(x, r))
                continue;
            if (h->own_ptrs)
                assert(strcmp(((char *const *)x)[r], ((char *const *)y)[r]) == 0);
            else
                assert(memcmp((const char *)x + r * h->elem_size,
                              (const char *)y + r * h->elem_size, h->elem_size) == 0);
        }
    }
}

static df_t *random_table(int n)
{
    static const char *words[] = { "b", "a", "", "aa", "Z", "a longer piece of text" };
    char **s = NULL;
    double *f = NULL;
    int *id = NULL;
    for (int i = 0; i < n; i++) {
        if (rand() % 9 == 0) df_push_null(s);
        else df_push(s, (char *)words[rand() % 6]);
        if (rand() % 9 == 0) df_push_null(f);
        else df_push(f, (rand() % 20) * 0.5);
        df_push(id, i);
    }
    df_t *df = df_new();
    df_add(df, "s", s);
    df_add(df, "f", f);
    df_add(df, "id", id);
    return df;
}

static void test_sort(void)
{
    srand(1);
    for (int it = 0; it < 300; it++) {
        df_t *df = random_table(it % 50 == 0 ? 20000 : rand() % 300);
        df_t *one = df_clone(df), *many = df_clone(df);
        df_order order = rand() % 2 ? DF_ASC : DF_DESC;

        df_set_threads(1);
        assert(df_sort_by(one, (df_sort_key){ "s", order }, df_desc("f")));
        df_set_threads(2 + rand() % 7);
        assert(df_sort_by(many, (df_sort_key){ "s", order }, df_desc("f")));
        assert_same(one, many);

        df_free(one);
        df_free(many);
        df_free(df);
    }
}

static void test_parquet(void)
{
    static const char *files[] = {
        "tests/data/types_snappy.parquet", "tests/data/types_v2.parquet",
        "tests/data/delta.parquet", "tests/data/int96.parquet",
        "tests/data/zstd.parquet", "tests/data/nested.parquet", "tests/data/times.parquet",
        "tests/data/times_huge.parquet",
        "tests/data/damaged_repeated_name.parquet",
    };
    for (size_t i = 0; i < sizeof(files) / sizeof(*files); i++) {
        for (int round = 0; round < 20; round++) {
            df_set_threads(1);
            df_t *one = df_read_parquet(files[i]);
            df_set_threads(4);
            df_t *many = df_read_parquet(files[i]);
            assert(!one == !many);
            if (one)
                assert_same(one, many);
            df_free(one);
            df_free(many);
        }
    }
}

static void thread_limit_worker(void *ctx, size_t task, size_t worker)
{
    (void)ctx;
    (void)worker;
    for (int i = 0; i < 1000; i++) {
        if (task % 2 == 0)
            df_set_threads((i % 4) + 1);
        else
            assert(df_threads() >= 1);
    }
}

int main(void)
{
    df_set_threads(0);
    assert(df_threads() >= 1);
    df_set_threads(3);
    assert(df_threads() == 3);

    test_sort();
    test_parquet();
    df__parallel(8, 4, thread_limit_worker, NULL);
    df_set_threads(0);
    puts("Threaded results match single-threaded results.");
    return 0;
}
