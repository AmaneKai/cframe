#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    df_t *df = df_read_parquet("data/sample.parquet");
    if (!df) {
        puts(df_error());
        return 1;
    }
    printf("%zu rows, %zu columns\n", df_nrows(df), df->ncols);
    df_head(df, 3);
    df_select(df, "s", "i32", "d");
    df_print(df, 0);
    df_free(df);
    return 0;
}
