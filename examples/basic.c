/*
 * basic.c - a short tour of CFrames.
 *
 * Build and run from the repository root:
 *     cc -std=c11 -I. examples/basic.c -o build_basic && ./build_basic
 */
#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    /* 1. Make a dataframe from literal series. DF_NULL and NULL mark missing values. */
    df_t *df = df_from(
        df_series("city",  char *,  "Tokyo", "Osaka", NULL,    "Sapporo", "Fukuoka"),
        df_series("pop_k", int64_t, 14000,   2700,    1500,    DF_NULL,   1600),
        df_series("temp",  double,  16.5,    17.1,    15.8,    9.2,       17.3)
    );
    if (!df) return 1;

    /* 2. Build a column by hand and add it. The dataframe now owns it. */
    char **region = NULL;
    df_push_str(region, "Kanto");
    df_push_str(region, "Kansai");
    df_push_str(region, "Kansai");
    df_push_null(region);
    df_push_str(region, "Kyushu");
    df_add(df, "region", region);

    printf("--- All rows ---\n");
    df_print(df, 0);

    /* 3. Read columns as plain C arrays. */
    char   **city  = df_col(df, "city");
    int64_t *pop   = df_col(df, "pop_k");
    double  *temp  = df_col(df, "temp");

    printf("\nNulls: city=%zu pop_k=%zu region=%zu\n",
           df_null_count(city), df_null_count(pop), df_null_count(region));

    /* 4. Keep complete rows where the temperature is above 16 degrees. */
    df_filter(df, i,
        !df_is_null(city, i) && !df_is_null(pop, i) && temp[i] > 16.0);

    printf("\n--- Complete rows, temp > 16 ---\n");
    df_print(df, 0);

    df_free(df);
    return 0;
}
