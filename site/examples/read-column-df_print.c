#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    df_t *df = df_from(
        df_series("city", char *, "Tokyo", "Osaka", "Kyoto"),
        df_series("pop",  int,     14000,   2700,    1460));
    df_print(df, 2);
    df_free(df);
    return 0;
}
