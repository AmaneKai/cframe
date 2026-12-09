#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    df_t *df = df_from(
        df_series("city",  char *,  "Tokyo", "Osaka", "Tokyo", "Osaka"),
        df_series("sales", double,   1234567.891, 20.5, DF_NULL, 40.0));
    for (size_t c = 0; c < df->ncols; c++) {
        df_type t = df_col_type(df, c);
        printf("%zu: %s\n", c, t == DF_T_STR ? "text" : t == DF_T_DOUBLE ? "double" : "other");
    }
    df_free(df);
    return 0;
}
