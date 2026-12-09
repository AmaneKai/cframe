#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    df_datetime t = df_datetime_ymd_hms(2026, 9, 1, 13, 45, 7);
    printf("%lld microseconds\n", (long long)t.us);
    return 0;
}
