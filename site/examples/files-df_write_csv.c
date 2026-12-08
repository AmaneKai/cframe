#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    df_t *df = df_from(
        df_series("zip",   char *, "00501", "02134"),
        df_series("price", double,  3.0,     DF_NULL));

    if (!df_write_csv(df, "out.csv"))
        puts(df_error());

    char line[64];
    FILE *f = fopen("out.csv", "r");
    while (fgets(line, sizeof(line), f))
        fputs(line, stdout);
    fclose(f);
    df_free(df);
    return 0;
}
