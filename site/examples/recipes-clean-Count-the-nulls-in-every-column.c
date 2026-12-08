#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    df_t *df = df_from(
        df_series("a", int, 1, DF_NULL, DF_NULL),
        df_series("b", int, DF_NULL, 2, 3));

    for (size_t c = 0; c < df->ncols; c++) {
        int *col = df_col_at(df, c, int);
        printf("%s: %zu\n", df_col_name(col), df_null_count(col));
    }
    df_free(df);
    return 0;
}
