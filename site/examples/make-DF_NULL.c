#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    int *x = NULL;
    df_push(x, 1);
    df_push(x, DF_NULL);
    df_push(x, 0);                      /* a real zero */

    for (size_t i = 0; i < df_len(x); i++)
        printf("row %zu: %s\n", i, df_is_null(x, i) ? "null" : "value");
    df_col_free(x);
    return 0;
}
