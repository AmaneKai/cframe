#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    df_t *df = df_new();
    df_add_series(df, "x", int, 1, 2, 3);
    printf("%zu rows, %zu columns\n", df_nrows(df), df->ncols);
    df_free(df);
    return 0;
}
