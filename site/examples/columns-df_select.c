#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    df_t *df = df_from(
        df_series("name", char *, "ann", "bob", "cat", "dan"),
        df_series("team", char *, "red", "blue", "red", "blue"),
        df_series("score", int64_t, 70, 90, DF_NULL, 90));

    df_select(df, "score", "name");
    df_print(df, 0);
    df_free(df);
    return 0;
}
