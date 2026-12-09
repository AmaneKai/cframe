#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    int64_t *x = df_series("x", int64_t, 9007199254740993LL, 0);

    df_val total = df_col_sum(x);
    printf("exact:  %lld\n", (long long)total.i);
    printf("double: %.0f\n", df_val_f64(total));
    df_col_free(x);
    return 0;
}
