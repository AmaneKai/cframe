#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    df_t *df = df_from(df_series("x", int, 1, 2));
    df_t *copy = df_clone(df);

    int *x = df_col(copy, "x", int);
    df_set(x, 0, 100);

    df_print(df, 0);
    df_print(copy, 0);
    df_free(df);
    df_free(copy);
    return 0;
}
