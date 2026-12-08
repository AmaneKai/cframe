#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    df_t *df = df_from(
        df_series("a", int, 1, DF_NULL, 3),
        df_series("b", int, 1, 2,       DF_NULL));
    df_drop_any_null(df);
    df_print(df, 0);
    df_free(df);
    return 0;
}
