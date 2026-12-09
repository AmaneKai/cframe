#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    df_t *df = df_from(
        df_series("city",  char *,  "Tokyo", "Osaka", "Tokyo", "Osaka"),
        df_series("sales", double,   1234567.891, 20.5, DF_NULL, 40.0));
    char **city = df_require_col(df, "city", char *);
    df_derive_format(df, "label", i, "%s-%zu", city[i], i + 1);
    df_print(df, 0);
    df_free(df);
    return 0;
}
