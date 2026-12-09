#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    df_t *df = df_from(
        df_series("city",  char *,  "Tokyo", "Osaka", "Tokyo", "Osaka"),
        df_series("sales", double,   1234567.891, 20.5, DF_NULL, 40.0));
    df_write_csv_opts(df, "out.csv", (df_write_opts){
        .delim = ';', .float_decimals = 2, .thousands_sep = ',',
        .quote = DF_QUOTE_NEEDED,
    });
    df_free(df);
    FILE *f = fopen("out.csv", "r");
    char line[128];
    while (fgets(line, sizeof(line), f))
        fputs(line, stdout);
    fclose(f);
    return 0;
}
