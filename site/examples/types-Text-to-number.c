#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>
#include <stdlib.h>

int main(void)
{
    df_t *df = df_from(df_series("s", char *, "12", "x", "7"));
    char **s = df_col(df, "s", char *);

    int64_t *n = NULL;
    for (size_t i = 0; i < df_nrows(df); i++) {
        char *end;
        long v = strtol(s[i], &end, 10);
        if (end != s[i] && *end == '\0')
            df_push(n, v);
        else
            df_push_null(n);
    }
    df_add(df, "n", n);
    df_print(df, 0);
    df_free(df);
    return 0;
}
