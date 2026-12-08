#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    df_t *df = df_from(df_series("n", int64_t, 10, 20));

    int64_t *n = df_col(df, "n", int64_t);
    if (n)
        printf("n[1] = %lld\n", (long long)n[1]);

    if (!df_col(df, "n", double))
        puts(df_error());
    df_free(df);
    return 0;
}
