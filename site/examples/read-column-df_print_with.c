#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    df_t *df = df_from(
        df_series("city",  char *,  "Tokyo", "Osaka", "Tokyo", "Osaka"),
        df_series("sales", double,   1234567.891, 20.5, DF_NULL, 40.0));
    df_print_with(df, (df_print_opts){ .float_decimals = 2, .thousands_sep = ',' });
    df_free(df);
    return 0;
}
