#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    df_datetime t;
    df_parse_datetime("2026-09-01 13:45:07.25", &t);
    printf("%d\n", df_microsecond(t));
    return 0;
}
