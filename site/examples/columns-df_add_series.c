#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    df_t *df = df_from(df_series("a", int, 1, 2));
    df_add_series(df, "note", char *, "ok", DF_NULL);
    df_print(df, 0);

    if (!df_add_series(df, "short", int, 1))
        puts(df_error());
    df_free(df);
    return 0;
}
