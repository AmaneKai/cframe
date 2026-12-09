#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    df_t *df = df_from(
        df_series("city",  char *,  "Tokyo", "Osaka", "Tokyo", "Osaka"),
        df_series("sales", double,   1234567.891, 20.5, DF_NULL, 40.0));
    double *sales = df_col(df, "sales", double);
    df_derive_replace(df, "sales", double, i, sales[i] * 2);
    df_print(df, 0);
    df_free(df);
    return 0;
}
