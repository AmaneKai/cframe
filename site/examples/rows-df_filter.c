#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    df_t *df = df_from(
        df_series("name", char *, "ann", "bob", "cat", "dan"),
        df_series("team", char *, "red", "blue", "red", "blue"),
        df_series("score", int64_t, 70, 90, DF_NULL, 90));

    int64_t *score = df_col(df, "score", int64_t);
    df_filter(df, i, !df_is_null(score, i) && score[i] >= 80);
    df_print(df, 0);
    df_free(df);
    return 0;
}
