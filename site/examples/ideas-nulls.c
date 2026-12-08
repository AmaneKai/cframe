#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    df_t *df = df_from(df_series("age", int64_t, 30, DF_NULL, 5));
    df_t *copy = df_clone(df);

    int64_t *age = df_col(df, "age", int64_t);
    df_filter(df, i, age[i] < 18);                       /* keeps the null */
    printf("without the test: %zu rows\n", df_nrows(df));

    int64_t *age2 = df_col(copy, "age", int64_t);
    df_filter(copy, i, !df_is_null(age2, i) && age2[i] < 18);
    printf("with the test:    %zu rows\n", df_nrows(copy));

    df_free(df);
    df_free(copy);
    return 0;
}
