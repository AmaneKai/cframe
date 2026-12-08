#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    int *x = df_series("x", int, 1, DF_NULL, DF_NULL);
    printf("%zu\n", df_null_count(x));
    df_col_free(x);
    return 0;
}
