#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    df_t *df = df_from(df_series("x", int, 1));
    printf("before: %d\n", df_ok(df));

    df_select(df, "nope");
    printf("after:  %d (%s)\n", df_ok(df), df_error());

    printf("NULL:   %d\n", df_ok(NULL));
    df_free(df);
    return 0;
}
