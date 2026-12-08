#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    int64_t *x = df_series("x", int64_t, 4, 1, DF_NULL, 3, 2);
    int64_t out = 0;
    if (df_col_min_int(x, &out))
        printf("%lld\n", (long long)out);
    df_col_free(x);
    return 0;
}
