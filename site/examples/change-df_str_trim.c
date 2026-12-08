#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    df_t *df = df_from(df_series("s", char *, "  a ", "b   "));
    char **s = df_col(df, "s", char *);
    df_str_trim(s);
    printf("[%s] [%s]\n", s[0], s[1]);
    df_free(df);
    return 0;
}
