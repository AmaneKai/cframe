#define DF_IMPLEMENTATION
#include "df.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

int main(void)
{
    df_t *df = df_from(
        df_series("name",  char *,  "alice", "bob",   "charlie 東京", "diana"),
        df_series("age",   int64_t, 25,      DF_NULL, 19,             28),
        df_series("score", double,  95.50,   88.00,   91.25,          0.00)
    );

    assert(df_nrows(df) == 4);
    printf("--- Full DataFrame ---\n");
    df_print(df, 10);

    int64_t *age   = df_col(df, "age");
    double  *score = df_col(df, "score");
    assert(df_is_null(age, 1));

    df_filter(df, i, !df_is_null(age, i) && score[i] > 90.0);

    assert(df_nrows(df) == 2);
    printf("\n--- Filtered (age != NULL && score > 90) ---\n");
    df_print(df, 10);

    df_free(df);
    printf("\nAll df_from + df_series + df_filter tests passed!\n");
    return 0;
}
