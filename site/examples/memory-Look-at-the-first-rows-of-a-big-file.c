#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    FILE *f = fopen("big.csv", "w");
    fputs("n\n", f);
    for (int i = 0; i < 100000; i++)
        fprintf(f, "%d\n", i);
    fclose(f);

    df_t *df = df_read_csv_opts("big.csv", (df_csv_opts){ .max_rows = 3 });
    df_print(df, 0);
    df_free(df);
    return 0;
}
