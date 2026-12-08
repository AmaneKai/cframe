#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    char **s = df_series("s", char *, "a", DF_NULL);
    for (size_t i = 0; i < df_len(s); i++)
        printf("%s\n", df_is_null(s, i) ? "(null)" : s[i]);
    df_col_free(s);
    return 0;
}
