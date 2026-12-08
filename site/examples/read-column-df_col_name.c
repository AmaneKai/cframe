#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    df_t *df = df_from(df_series("price", double, 1.0));
    printf("%s\n", df_col_name(df_col_at(df, 0, double)));
    df_free(df);
    return 0;
}
