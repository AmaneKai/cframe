#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    int *x = NULL;
    df_push(x, 1);
    df_col_free(x);
    printf("x is %s\n", x ? "not NULL" : "NULL");
    return 0;
}
