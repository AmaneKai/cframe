#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    df_t *df = df_from(
        df_series("city",  char *,  "Tokyo", "Osaka", "Tokyo", "Osaka"),
        df_series("sales", double,   1234567.891, 20.5, DF_NULL, 40.0));
    /* fill a missing value with the average of its city */
    df_window(df, "avg", df_group_mean("sales"), DF_COLS("city"));
    df_fill_null_from(df, "sales", "avg");
    df_print(df, 0);
    df_free(df);
    return 0;
}
