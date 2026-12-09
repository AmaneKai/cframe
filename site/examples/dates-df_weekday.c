#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    df_date d = df_date_ymd(2024, 2, 29);
    df_datetime t = df_datetime_ymd_hms(2026, 9, 1, 13, 45, 7);
    printf("%d %d\n", df_weekday(d), df_weekday(t));
    return 0;
}
