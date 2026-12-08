#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    df_t *df = df_from(
        df_series("name",  char *,  "ann", "bob", "cat", "dan", "eve"),
        df_series("team",  char *,  "red", "blue", "red", "blue", "red"),
        df_series("score", int64_t,  70,    90,     85,    60,     DF_NULL));

    df_keep_where(df, df_when_text("name", DF_GT, "bob"));
    df_print(df, 0);
    df_free(df);
    return 0;
}
