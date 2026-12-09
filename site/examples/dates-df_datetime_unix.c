#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    df_datetime t;
    df_parse_datetime("2024-01-15 12:30:00.75", &t);
    printf("%lld\n", (long long)df_datetime_unix(t));
    return 0;
}
