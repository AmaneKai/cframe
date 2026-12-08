#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    df_chunks *it = df_chunks_parquet("data/groups.parquet", (df_parquet_opts){
        .where = DF_WHERE(df_when("n", DF_GE, 80)),
    });
    for (df_t *part; (part = df_chunks_next(it)); df_free(part))
        printf("%zu rows passed\n", df_nrows(part));
    printf("%zu row groups skipped\n", df_chunks_skipped(it));
    df_chunks_close(it);
    return 0;
}
