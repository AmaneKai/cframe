#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>
#include <string.h>

int main(void)
{
    const char *csv =
        "name,team,score\n"
        "ann,red,70\n"
        "bob,blue,90\n"
        "cat,red,85\n"
        "dan,blue,60\n"
        "eve,red,\n";

    df_t *df = df_read_csv_mem_opts(csv, strlen(csv), (df_csv_opts){
        .where = DF_WHERE(df_when("score", DF_LT, 80)),
    });
    df_print(df, 0);
    df_free(df);
    return 0;
}
