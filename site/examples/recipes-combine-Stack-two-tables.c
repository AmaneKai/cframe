#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    df_t *a = df_from(df_series("id", int, 1, 2), df_series("name", char *, "ann", "bob"));
    df_t *b = df_from(df_series("id", int, 3),    df_series("name", char *, "cat"));

    df_append(a, b);
    df_print(a, 0);
    df_free(a);
    df_free(b);
    return 0;
}
