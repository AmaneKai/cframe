#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>
#include <string.h>

int main(void)
{
    const char *bad[] = { "a,b\n1,2,3\n", "a\n\"open\n", "a,a\n1,2\n" };
    for (int i = 0; i < 3; i++)
        if (!df_read_csv_mem(bad[i], strlen(bad[i])))
            puts(df_error());

    if (!df_read("no-such-file.csv"))
        puts(df_error());
    return 0;
}
