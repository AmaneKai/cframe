#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    df_date d = df_date_ymd(2026, 9, 1);
    printf("%d days since 1970, weekday %d\n", d.days, df_weekday(d));
    return 0;
}
