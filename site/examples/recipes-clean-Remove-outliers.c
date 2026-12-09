#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    df_t *df = df_from(df_series("x", double, 1, 12, 13, 14, 15, 900));
    double *x = df_col(df, "x", double);
    double low = df_val_f64(df_col_quantile(x, 0.05)), high = df_val_f64(df_col_quantile(x, 0.95));

    df_filter(df, i, x[i] >= low && x[i] <= high);
    df_print(df, 0);
    df_free(df);
    return 0;
}
