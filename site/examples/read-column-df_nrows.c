#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    df_t *df = df_from(df_series("x", int, 1, 2, 3));
    printf("%zu\n", df_nrows(df));
    printf("%zu\n", df_nrows(NULL));
    df_free(df);
    return 0;
}
