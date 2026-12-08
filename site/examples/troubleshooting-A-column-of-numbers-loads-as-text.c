#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>
#include <string.h>

int main(void)
{
    const char *text = "price\n10\n12\n$15\n";
    df_t *df = df_read_csv_mem_opts(text, strlen(text),
        (df_csv_opts){ .types = DF_TYPES({"price", DF_CSV_INT}) });
    if (!df)
        puts(df_error());
    df_free(df);
    return 0;
}
