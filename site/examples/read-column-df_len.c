#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    int *x = df_series("x", int, 4, 5, 6);
    printf("%zu\n", df_len(x));
    df_col_free(x);
    return 0;
}
