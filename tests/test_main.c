#define DF_IMPLEMENTATION
#include "df.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static void print_temp(const df_t *df)
{
    char   **n = df_col(df, "name");
    int64_t *a = df_col(df, "age");
    double  *s = df_col(df, "score");

    printf("+------------+-------+--------+\n");
    printf("| %-10s | %5s | %6s |\n", "name", "age", "score");
    printf("+------------+-------+--------+\n");
    for (size_t i = 0; i < df_nrows(df); i++) {
        if (df_is_null(a, i))
            printf("| %-10s | %5s | %6.2f |\n", n[i], "NULL", s[i]);
        else
            printf("| %-10s | %5lld | %6.2f |\n", n[i], (long long)a[i], s[i]);
    }
    printf("+------------+-------+--------+\n");
}

int main(void)
{
    char   **names  = NULL;
    int64_t *ages   = NULL;
    double  *scores = NULL;

    df_push_str(names, "alice");   df_push(ages, 25);      df_push(scores, 95.50);
    df_push_str(names, "bob");     df_push_null(ages);     df_push(scores, 88.00);
    df_push_str(names, "charlie"); df_push(ages, 19);      df_push(scores, 91.25);

    df_t *df = df_new();
    df_add(df, "name",  names);
    df_add(df, "age",   ages);
    df_add(df, "score", scores);

    printf("Before filter (3 rows):\n");
    print_temp(df);

    /* Filter: keep rows where age is NOT null AND score > 90.0 */
    int64_t *a = df_col(df, "age");
    double  *s = df_col(df, "score");
    df_filter(df, i, !df_is_null(a, i) && s[i] > 90.0);

    printf("\nAfter filter (2 rows):\n");
    print_temp(df);

    assert(df_nrows(df) == 2);

    df_free(df);
    printf("All df_t + df_filter tests passed!\n");
    return 0;
}
