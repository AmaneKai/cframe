#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    FILE *f = fopen("orders.csv", "w");
    fputs("date,city,item,qty,price\n"
          "2026-01-05,Tokyo,pen,10,1.5\n"
          "2026-01-06,osaka ,book,1,12\n"
          "2026-02-02,Tokyo,book,2,12\n"
          "2026-02-03,Kyoto,pen,,1.5\n"
          "2026-03-01,Osaka,bag,1,30\n", f);
    fclose(f);

    df_t *df = df_read_csv_opts("orders.csv", (df_csv_opts){
        .types = DF_TYPES({"date", DF_CSV_DATE}),
    });
    if (!df) {
        puts(df_error());
        return 1;
    }

    char **city = df_col(df, "city", char *);
    df_str_trim(city);
    df_str_lower(city);
    df_fill_null(df_col(df, "qty", int64_t), 0);

    int64_t *qty = df_col(df, "qty", int64_t);
    double *price = df_col(df, "price", double);
    df_derive(df, "total", double, i, (double)qty[i] * price[i]);

    df_t *report = df_summarize(df, DF_COLS("city"), df_sum("total", "revenue"));
    df_sort(report, "revenue", DF_DESC);

    if (!df_ok(df) || !report || !df_write_csv(report, "report.csv"))
        puts(df_error());
    else
        puts("saved report.csv");

    df_free(report);
    df_free(df);
    return 0;
}
