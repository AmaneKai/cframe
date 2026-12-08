#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    FILE *f = fopen("wide.csv", "w");
    fputs("a,b,c,d,e\n1,2,3,4,5\n", f);
    fclose(f);

    df_t *df = df_read_csv_opts("wide.csv",
                                (df_csv_opts){ .usecols = DF_COLS("b", "e") });
    df_print(df, 0);
    df_free(df);
    return 0;
}
