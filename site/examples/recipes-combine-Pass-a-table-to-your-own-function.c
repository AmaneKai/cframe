#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

static double mean_of(const df_t *df, const char *name)
{
    return df_val_f64(df_col_mean(df_col(df, name, double)));
}

int main(void)
{
    df_t *df = df_from(df_series("x", double, 1, 2, 6));
    printf("%g\n", mean_of(df, "x"));
    df_free(df);
    return 0;
}
