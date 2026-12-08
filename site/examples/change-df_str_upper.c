#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    df_t *df = df_from(df_series("s", char *, "osaka"));
    char **s = df_col(df, "s", char *);
    df_str_upper(s);
    puts(s[0]);
    df_free(df);
    return 0;
}
