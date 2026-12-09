#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    df_datetime a, b;
    df_parse_datetime("2026-01-05 01:00:00.5", &a);
    df_parse_datetime("2026-01-05T10:00:00.5+09:00", &b);   /* the same time */
    printf("%d\n", a.us == b.us);
    return 0;
}
