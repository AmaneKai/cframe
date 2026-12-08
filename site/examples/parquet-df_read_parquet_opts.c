#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    df_t *df = df_read_parquet_opts("data/sample.parquet", (df_parquet_opts){
        .usecols  = DF_COLS("s", "f64"),
        .max_rows = 4,
    });
    df_print(df, 0);
    df_free(df);
    return 0;
}
