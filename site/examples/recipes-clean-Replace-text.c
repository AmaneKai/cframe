#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>
#include <string.h>

int main(void)
{
    df_t *df = df_from(df_series("country", char *, "UK", "Japan", "UK"));
    char **c = df_col(df, "country", char *);

    for (size_t i = 0; i < df_nrows(df); i++)
        if (strcmp(c[i], "UK") == 0)
            df_set(c, i, "United Kingdom");
    df_print(df, 0);
    df_free(df);
    return 0;
}
