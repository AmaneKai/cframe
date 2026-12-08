#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    df_t *a = df_from(df_series("id", int, 1));
    df_t *b = df_from(df_series("id", char *, "1"));

    if (!df_join(a, b, "id", DF_JOIN_INNER))
        puts(df_error());
    df_free(a);
    df_free(b);
    return 0;
}
