#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    FILE *f = fopen("sales.csv", "w");
    fputs("id,city,amount\n", f);
    for (int i = 1; i <= 10; i++)
        fprintf(f, "%d,%s,%d\n", i, i % 3 ? "Tokyo" : "Osaka", i * 10);
    fclose(f);

    df_chunks *it = df_chunks_csv("sales.csv", (df_csv_opts){0}, 4);
    for (df_t *part; (part = df_chunks_next(it)); df_free(part))
        printf("a part with %zu rows\n", df_nrows(part));
    printf("ok: %d\n", df_chunks_ok(it));
    df_chunks_close(it);
    return 0;
}
