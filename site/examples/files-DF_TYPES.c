#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>
#include <string.h>

int main(void)
{
    const char *text = "code,ok\n007,true\n";
    df_csv_opts opts = {
        .types = DF_TYPES({"code", DF_CSV_STRING}, {"ok", DF_CSV_BOOL}),
    };
    df_t *df = df_read_csv_mem_opts(text, strlen(text), opts);
    printf("code = %s\n", df_col(df, "code", char *)[0]);
    printf("ok = %d\n", df_col(df, "ok", bool)[0]);
    df_free(df);

    const char *bad = "n\nabc\n";
    if (!df_read_csv_mem_opts(bad, strlen(bad),
            (df_csv_opts){ .types = DF_TYPES({"n", DF_CSV_INT}) }))
        puts(df_error());
    return 0;
}
