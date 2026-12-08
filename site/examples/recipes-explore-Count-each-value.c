#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    df_t *df = df_from(
        df_series("name",  char *,  "ann", "bob", "cat", "dan", "eve"),
        df_series("team",  char *,  "red", "blue", "red", "blue", "red"),
        df_series("score", int64_t,  70,    90,     85,    90,     DF_NULL));

    df_t *counts = df_summarize(df, DF_COLS("team"), df_count("n"));
    df_sort(counts, "n", DF_DESC);
    df_print(counts, 0);
    df_free(counts);
    df_free(df);
    return 0;
}
