#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    df_t *df = df_from(df_series("x", int, 3, 1, 2));

    df_sort(df, "x", DF_ASC);
    df_rename(df, "missing", "y");      /* this step fails */
    df_head(df, 2);

    if (!df_ok(df))
        printf("a step failed: %s\n", df_error());
    df_free(df);
    return 0;
}
