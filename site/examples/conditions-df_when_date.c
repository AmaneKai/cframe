#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    df_t *df = df_from(
        df_series("name", char *, "ann", "bob", "cat"),
        df_series("born", df_date, df_date_ymd(1990, 5, 1), df_date_ymd(2001, 12, 31), df_date_ymd(1985, 1, 15)));

    df_keep_where(df, df_when_date("born", DF_GE, df_date_ymd(1990, 1, 1)));
    df_print(df, 0);
    df_free(df);
    return 0;
}
