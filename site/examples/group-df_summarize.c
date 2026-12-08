#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    df_t *df = df_from(
        df_series("city", char *, "Tokyo", "Osaka", "Tokyo", "Tokyo"),
        df_series("year", int,     2025,    2025,    2026,    2026),
        df_series("sales", int64_t, 10,     20,      30,      DF_NULL));

    df_t *g = df_summarize(df, DF_COLS("city", "year"),
                           df_count("rows"),
                           df_sum("sales", "total"));
    if (!g) {
        puts(df_error());
        return 1;
    }
    df_print(g, 0);
    df_free(g);
    df_free(df);
    return 0;
}
