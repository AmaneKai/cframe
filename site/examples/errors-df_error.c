#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    df_t *df = df_from(df_series("age", int64_t, 30));

    int *age = df_col(df, "age", int);          /* the wrong type */
    if (!age)
        puts(df_error());

    if (!df_col(df, "height", double))
        puts(df_error());
    df_free(df);
    return 0;
}
