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

    df_t *df = df_read_csv("people.csv");
    df_print(df, 0);

    int64_t *age = df_col(df, "age", int64_t);
    printf("bob's age is %s\n", df_is_null(age, 1) ? "missing" : "known");
    df_free(df);
    return 0;
}
