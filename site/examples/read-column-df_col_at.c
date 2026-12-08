#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    df_t *df = df_from(
        df_series("a", int, 1),
        df_series("b", int, 2));

    for (size_t c = 0; c < df->ncols; c++) {
        int *col = df_col_at(df, c, int);
        printf("%s = %d\n", df_col_name(col), col[0]);
    }
    df_free(df);
    return 0;
}
