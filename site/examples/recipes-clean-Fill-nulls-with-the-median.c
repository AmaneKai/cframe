#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    df_t *df = df_from(df_series("x", double, 1, DF_NULL, 3, 10));
    double *x = df_col(df, "x", double);

    df_fill_null(x, df_val_f64(df_col_median(x)));
    df_print(df, 0);
    df_free(df);
    return 0;
}
