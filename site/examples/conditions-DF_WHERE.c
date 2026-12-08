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

    df_t *df = df_read_csv_opts("sales.csv", (df_csv_opts){
        .where = DF_WHERE(df_when("amount", DF_GT, 50),
                          df_when_text("city", DF_EQ, "Tokyo")),
    });
    df_print(df, 0);
    df_free(df);
    return 0;
}
