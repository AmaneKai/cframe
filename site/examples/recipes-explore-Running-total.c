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
    int64_t *run = NULL, sum = 0;
    for (size_t i = 0; i < df_nrows(df); i++) {
        sum += score[i];                    /* a null reads as 0 */
        df_push(run, sum);
    }
    df_add(df, "running", run);
    df_print(df, 0);
    df_free(df);
    return 0;
}
