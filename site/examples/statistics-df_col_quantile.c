#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    int64_t *x = df_series("x", int64_t, 4, 1, DF_NULL, 3, 2);
    printf("%g\n", df_val_f64(df_col_quantile(x, 0.25)));
    df_col_free(x);
    return 0;
}
