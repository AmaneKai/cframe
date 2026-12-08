#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    df_t *df = df_from(
        df_series("city", char *,  "Tokyo", "Osaka", "Kyoto"),
        df_series("temp", double,   16.5,    17.1,    9.2));
    if (!df) {
        puts(df_error());
        return 1;
    }

    double *temp = df_col(df, "temp", double);
    df_filter(df, i, temp[i] > 10.0);

    df_print(df, 0);
    df_free(df);
    return 0;
}
