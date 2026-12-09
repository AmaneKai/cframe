#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    df_t *df = df_from(
        df_series("city",  char *,  "Tokyo", "Osaka", "Tokyo", "Osaka"),
        df_series("sales", double,   1234567.891, 20.5, DF_NULL, 40.0));
    double *sales = df_require_col(df, "sales", double);
    double *tax   = df_require_col(df, "tax", double);   /* missing */

    df_derive(df, "total", double, i, sales[i] + tax[i]);  /* does nothing */

    if (!df_ok(df))
        puts(df_error());
    df_free(df);
    return 0;
}
