#define DF_IMPLEMENTATION
#include "df.h"
#include <assert.h>
#include <stdio.h>

int main(void)
{
    const char **names = NULL;
    int64_t *ages = NULL;
    double *scores = NULL;

    df_push(names, "alice");   df_push(ages, 25); df_push(scores, 95.50);
    df_push(names, "bob");     df_push(ages, 31); df_push(scores, 88.00);
    df_push(names, "charlie"); df_push(ages, 19); df_push(scores, 91.25);

    assert(df_len(names) == 3);
    assert(df_len(ages) == 3);
    assert(df_len(scores) == 3);

    /* temp printer until df_print() is built */
    printf("+------------+-------+--------+\n");
    printf("| %-10s | %5s | %6s |\n", "name", "age", "score");
    printf("+------------+-------+--------+\n");
    for (size_t i = 0; i < df_len(names); i++) {
        printf("| %-10s | %5lld | %6.2f |\n",
               names[i], (long long)ages[i], scores[i]);
    }
    printf("+------------+-------+--------+\n");

    df_col_free(names);
    df_col_free(ages);
    df_col_free(scores);
    return 0;
}
