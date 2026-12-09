#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    df_date d = df_date_from_unix(1705321800);
    printf("%d-%02d-%02d\n", df_year(d), df_month(d), df_day(d));
    return 0;
}
