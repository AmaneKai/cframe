#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    df_t *df = df_from(df_series("city", char *, "Tokyo", DF_NULL, DF_NULL));
    df_fill_null(df_col(df, "city", char *), "unknown");
    df_print(df, 0);
    df_free(df);
    return 0;
}
