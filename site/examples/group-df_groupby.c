#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    df_t *df = df_from(
        df_series("city", char *, "Tokyo", "Osaka", "Tokyo", "Tokyo"),
        df_series("year", int,     2025,    2025,    2026,    2026),
        df_series("sales", int64_t, 10,     20,      30,      DF_NULL));

    df_groupby(df, "year", df_count("rows"));
    df_print(df, 0);
    df_free(df);
    return 0;
}
