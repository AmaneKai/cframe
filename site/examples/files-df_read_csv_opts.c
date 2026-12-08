#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    FILE *f = fopen("people.csv", "w");
    fputs("name,age,zip,joined\n"
          "ann,31,00501,2026-01-05\n"
          "bob,NA,02134,2026-03-01\n", f);
    fclose(f);

    df_t *df = df_read_csv_opts("people.csv", (df_csv_opts){
        .usecols = DF_COLS("name", "zip", "joined"),
        .types   = DF_TYPES({"zip", DF_CSV_STRING}, {"joined", DF_CSV_DATE}),
    });
    if (!df) {
        puts(df_error());
        return 1;
    }
    df_print(df, 0);
    df_free(df);
    return 0;
}
