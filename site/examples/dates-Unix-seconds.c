#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    df_t *df = df_from(df_series("secs", int64_t, 1705321800, 1705408200));
    int64_t *secs = df_col(df, "secs", int64_t);

    /* A column of Unix seconds becomes a column of datetimes. */
    df_derive(df, "when", df_datetime, i, df_datetime_from_unix(secs[i]));

    df_datetime *when = df_col(df, "when", df_datetime);
    printf("year %d, hour %d\n", df_year(when[0]), df_hour(when[0]));
    df_print(df, 0);
    df_free(df);
    return 0;
}
