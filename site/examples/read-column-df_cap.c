#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    int *x = NULL;
    df_push(x, 1);
    printf("length %zu, capacity %zu\n", df_len(x), df_cap(x));
    df_col_free(x);
    return 0;
}
