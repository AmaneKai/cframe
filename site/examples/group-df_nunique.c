#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    df_t *df = df_from(
        df_series("city",  char *,  "Tokyo", "Osaka", "Tokyo", "Osaka"),
        df_series("sales", double,   1234567.891, 20.5, DF_NULL, 40.0));
    double *sales = df_col(df, "sales", double);
    df_derive(df, "large", bool, i, sales[i] > 30);

    df_t *g = df_summarize(df, DF_COLS("city"),
                           df_nunique("sales", "different"),
                           df_mean("large", "share_large"));
    df_print(g, 0);
    df_free(g);
    df_free(df);
    return 0;
}
