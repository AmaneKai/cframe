#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    df_t *df = df_from(
        df_series("name",  char *,  "ann", "bob", "cat", "dan", "eve"),
        df_series("team",  char *,  "red", "blue", "red", "blue", "red"),
        df_series("score", int64_t,  70,    90,     85,    60,     DF_NULL));

    df_window(df, "place", df_rank("score", DF_DESC), DF_COLS("team"));
    if (!df_ok(df))
        puts(df_error());
    df_print(df, 0);
    df_free(df);
    return 0;
}
