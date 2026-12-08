#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    df_t *df = df_from(df_series("at", int64_t, 3661));
    df_mark_datetime(df_col(df, "at", int64_t));
    df_print(df, 0);
    df_free(df);
    return 0;
}
