#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>
#include <string.h>

int main(void)
{
    const char *csv =
        "name,seen\n"
        "ann,2025-06-01 08:00:00\n"
        "bob,2026-03-01 09:30:00\n"
        "cat,2025-12-31 23:59:59\n";

    df_t *df = df_read_csv_mem_opts(csv, strlen(csv), (df_csv_opts){
        .types = DF_TYPES({"seen", DF_CSV_DATETIME}),
        .where = DF_WHERE(df_when_datetime("seen", DF_LT, df_datetime_ymd_hms(2026, 1, 1, 12, 0, 0))),
    });
    df_print(df, 0);
    df_free(df);
    return 0;
}
