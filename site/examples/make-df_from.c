#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    df_t *df = df_from(
        df_series("name",  char *, "ann", "bob"),
        df_series("score", double,  91.5,  78.0));
    df_print(df, 0);
    df_free(df);

    df_t *bad = df_from(
        df_series("a", int, 1, 2),
        df_series("b", int, 1));
    printf("bad is %s: %s\n", bad ? "not NULL" : "NULL", df_error());
    return 0;
}
