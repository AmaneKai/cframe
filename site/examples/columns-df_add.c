#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    df_t *df = df_from(df_series("a", int, 1, 2));

    int *b = NULL;
    df_push(b, 10);
    df_push(b, 20);
    if (!df_add(df, "b", b))
        df_col_free(b);

    df_print(df, 0);
    df_free(df);
    return 0;
}
