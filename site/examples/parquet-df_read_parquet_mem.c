#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    static unsigned char bytes[65536];
    FILE *f = fopen("data/sample.parquet", "rb");
    size_t len = fread(bytes, 1, sizeof(bytes), f);
    fclose(f);

    df_t *df = df_read_parquet_mem(bytes, len, (df_parquet_opts){0});
    printf("%zu rows from %zu bytes in memory\n", df_nrows(df), len);
    df_free(df);
    return 0;
}
