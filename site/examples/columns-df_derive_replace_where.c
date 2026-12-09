#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    df_t *df = df_from(
        df_series("city",  char *,  "Tokyo", "Osaka", "Tokyo", "Osaka"),
        df_series("sales", double,   1234567.891, 20.5, DF_NULL, 40.0));
    double *sales = df_col(df, "sales", double);
    df_derive_replace_where(df, "sales", int64_t, i,
                            !df_is_null(sales, i) && sales[i] > 30, (int64_t)sales[i]);
    df_print(df, 0);
    df_free(df);
    return 0;
}
