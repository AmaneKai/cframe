#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    df_t *df = df_from(df_series("age", int, 30, 999, 41));
    int *age = df_col(df, "age", int);

    for (size_t i = 0; i < df_nrows(df); i++)
        if (age[i] == 999)
            df_set_null(age, i);
    df_print(df, 0);
    df_free(df);
    return 0;
}
