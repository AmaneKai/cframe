#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    int64_t a = 0, b = 0;
    df_parse_time("2026-01-05 10:00:00+09:00", &a);
    df_parse_time("2026-01-05 01:00:00", &b);
    printf("same moment: %d\n", a == b);

    printf("accepted: %d\n", df_parse_time("05/01/2026", &a));
    return 0;
}
