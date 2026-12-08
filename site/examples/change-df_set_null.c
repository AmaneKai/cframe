#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    df_t *df = df_from(df_series("x", int, 1, 2, 3));
    df_set_null(df_col(df, "x", int), 1);
    df_print(df, 0);
    df_free(df);
    return 0;
}
