#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    df_t *df = df_from(
        df_series("a", int, 1, 1, 2),
        df_series("b", char *, "x", "x", "x"));

    df_t *u = df_summarize(df, DF_COLS("a", "b"), df_count("n"));
    df_drop(u, "n");
    df_print(u, 0);
    df_free(u);
    df_free(df);
    return 0;
}
