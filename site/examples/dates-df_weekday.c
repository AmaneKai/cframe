#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    int64_t t = 0;
    df_parse_time("2026-09-01 13:45:07", &t);
    printf("%d\n", df_weekday(t));
    return 0;
}
