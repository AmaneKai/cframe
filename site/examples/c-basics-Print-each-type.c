#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    int count = 3;
    int64_t big = 9000000000LL;
    size_t rows = 12;
    double price = 2.5;
    const char *name = "ann";

    printf("%d %lld %zu\n", count, (long long)big, rows);
    printf("%.2f %s\n", price, name);
    return 0;
}
