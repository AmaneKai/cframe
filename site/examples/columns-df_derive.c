#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    df_t *df = df_from(
        df_series("price", double, 2.5, 4.0),
        df_series("qty",   int,    2,   3));
    double *price = df_col(df, "price", double);
    int *qty = df_col(df, "qty", int);

    df_derive(df, "total", double, i, price[i] * qty[i]);
    df_print(df, 0);
    df_free(df);
    return 0;
}
