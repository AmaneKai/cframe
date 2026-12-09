#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>
#include <string.h>

int main(void)
{
    const char *csv =
        "name,born\n"
        "ann,1990-05-01\n"
        "bob,2001-12-31\n"
        "cat,1985-01-15\n";

    df_t *df = df_read_csv_mem_opts(csv, strlen(csv), (df_csv_opts){
        .types = DF_TYPES({"born", DF_CSV_DATE}),
        .where = DF_WHERE(df_when_date("born", DF_GE, df_date_ymd(1990, 1, 1))),
    });
    df_print(df, 0);
    df_free(df);
    return 0;
}
