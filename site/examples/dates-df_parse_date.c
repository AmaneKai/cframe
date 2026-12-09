#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    df_date d;
    if (df_parse_date("2024-02-29", &d))
        printf("%d days since 1970\n", d.days);
    printf("%d\n", df_parse_date("2024-02-30", &d));
    return 0;
}
