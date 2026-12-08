#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    df_chunks *it = df_chunks_parquet("data/sample.parquet", (df_parquet_opts){0});
    if (!it) {
        puts(df_error());
        return 1;
    }
    for (df_t *part; (part = df_chunks_next(it)); df_free(part))
        printf("a part with %zu rows\n", df_nrows(part));
    df_chunks_close(it);
    return 0;
}
