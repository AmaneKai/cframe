#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    df_t *df = df_from(
        df_series("name",  char *,  "ann", "bob", "cat", "dan", "eve"),
        df_series("team",  char *,  "red", "blue", "red", "blue", "red"),
        df_series("score", int64_t,  70,    90,     85,    90,     DF_NULL));

    df_t *avg = df_summarize(df, DF_COLS("team"), df_mean("score", "team_avg"));
    df_t *full = df_join(df, avg, "team", DF_JOIN_LEFT);
    df_print(full, 0);

    df_free(full);
    df_free(avg);
    df_free(df);
    return 0;
}
