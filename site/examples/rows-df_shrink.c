#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    int *x = NULL;
    for (int i = 0; i < 1000; i++)
        df_push(x, i);
    df_t *df = df_new();
    df_add(df, "x", x);

    df_head(df, 3);
    printf("capacity before: %zu\n", df_cap(df_col(df, "x", int)));
    df_shrink(df);
    x = df_col(df, "x", int);              /* the column moved */
    printf("capacity after:  %zu\n", df_cap(x));
    df_free(df);
    return 0;
}
