#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    df_t *df = df_from(
        df_series("name",  char *,  "ann", "bob", "cat", "dan", "eve"),
        df_series("team",  char *,  "red", "blue", "red", "blue", "red"),
        df_series("score", int64_t,  70,    90,     85,    90,     DF_NULL));

    int64_t *score = df_col(df, "score", int64_t);
    double total = df_val_f64(df_col_sum(score));

    df_derive_where(df, "share", double, i, !df_is_null(score, i),
                    100.0 * (double)score[i] / total);
    df_print(df, 0);
    df_free(df);
    return 0;
}
