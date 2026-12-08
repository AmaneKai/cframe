#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    df_t *df = df_from(df_series("day", int64_t, 0, 86400));
    df_mark_date(df_col(df, "day", int64_t));
    df_print(df, 0);
    df_free(df);
    return 0;
}
