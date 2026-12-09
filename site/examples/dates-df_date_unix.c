#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    printf("%lld\n", (long long)df_date_unix(df_date_ymd(2024, 1, 15)));
    return 0;
}
