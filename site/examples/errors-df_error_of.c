#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    df_t *df = df_from(df_series("age", int64_t, 30));

    int *age = df_require_col(df, "age", int);      /* the wrong type */
    double *fare = df_require_col(df, "fare", double);   /* no such column */
    if (!df_ok(df))
        puts(df_error_of(df));                      /* the first failure */
    puts(df_error());                               /* the latest failure */

    (void)age;
    (void)fare;
    df_free(df);
    return 0;
}
