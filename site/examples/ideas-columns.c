#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    df_t *df = df_from(df_series("price", double, 2.5, 4.0, 1.5));
    double *price = df_col(df, "price", double);

    double total = 0;
    for (size_t i = 0; i < df_len(price); i++)
        total += price[i];

    printf("total = %.1f\n", total);
    df_free(df);
    return 0;
}
