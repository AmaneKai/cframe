#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    int64_t *x = df_series("x", int64_t, 9007199254740993LL, 0);

    int64_t exact = 0;
    df_col_sum_int(x, &exact);
    printf("exact:  %lld\n", (long long)exact);
    printf("double: %.0f\n", df_col_sum(x));
    df_col_free(x);
    return 0;
}
