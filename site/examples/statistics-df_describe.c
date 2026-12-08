#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    df_t *df = df_from(
        df_series("city",  char *, "Tokyo", "Osaka", "Kyoto"),
        df_series("temp",  double,  16.5,    17.1,    DF_NULL),
        df_series("count", int,     3,       5,       10));
    df_describe(df);
    df_free(df);
    return 0;
}
