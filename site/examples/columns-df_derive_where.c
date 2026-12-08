#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    df_t *df = df_from(
        df_series("tip",  double, 2.0, 1.0, 3.0),
        df_series("fare", double, 10.0, 0.0, DF_NULL));
    double *tip = df_col(df, "tip", double);
    double *fare = df_col(df, "fare", double);

    df_derive_where(df, "percent", double, i,
                    !df_is_null(fare, i) && fare[i] > 0,
                    100 * tip[i] / fare[i]);
    df_print(df, 0);
    df_free(df);
    return 0;
}
