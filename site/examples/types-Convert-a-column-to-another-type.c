#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    df_t *df = df_from(df_series("n", int64_t, 1, DF_NULL, 3));
    int64_t *n = df_col(df, "n", int64_t);

    df_derive_where(df, "n2", double, i, !df_is_null(n, i), (double)n[i]);
    df_drop(df, "n");
    df_rename(df, "n2", "n");

    printf("now a double: %d\n", df_col(df, "n", double) != NULL);
    df_print(df, 0);
    df_free(df);
    return 0;
}
