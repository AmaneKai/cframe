#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>
#include <string.h>

int main(void)
{
    const char *text = "a;b;c\n1;-;3\n";
    df_t *df = df_read_csv_mem_opts(text, strlen(text), (df_csv_opts){
        .delim     = ';',
        .usecols   = DF_COLS("a", "b"),
        .na_values = DF_COLS("-"),
    });
    df_print(df, 0);
    df_free(df);
    return 0;
}
