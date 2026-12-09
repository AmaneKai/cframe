#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    df_t *df = df_from(
        df_series("name", char *, "ann", "bob", "cat"),
        df_series("seen", df_datetime, df_datetime_ymd_hms(2025, 6, 1, 8, 0, 0), df_datetime_ymd_hms(2026, 3, 1, 9, 30, 0), df_datetime_ymd_hms(2025, 12, 31, 23, 59, 59)));

    df_keep_where(df, df_when_datetime("seen", DF_LT, df_datetime_ymd_hms(2026, 1, 1, 12, 0, 0)));
    df_print(df, 0);
    df_free(df);
    return 0;
}
