#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

static bool report(const df_t *sales, const df_t *cities)
{
    /* Start every result as NULL: df_free(NULL) does nothing. */
    df_t *totals = NULL, *joined = NULL;
    bool ok = false;

    totals = df_summarize(sales, DF_COLS("city"), df_sum("amount", "total"));
    if (!totals)
        goto done;

    joined = df_join(totals, cities, "city", DF_JOIN_LEFT);
    if (!joined)
        goto done;

    if (!df_sort(joined, "total", DF_DESC))
        goto done;

    df_print(joined, 0);
    ok = true;

done:
    if (!ok)
        printf("report failed: %s\n", df_error());
    df_free(joined);
    df_free(totals);
    return ok;
}

int main(void)
{
    df_t *sales = df_from(
        df_series("city",   char *, "Tokyo", "Osaka", "Tokyo"),
        df_series("amount", int,     10,      20,      30));
    df_t *cities = df_from(
        df_series("city",   char *, "Tokyo", "Osaka"),
        df_series("region", char *, "Kanto", "Kansai"));

    report(sales, cities);
    report(cities, sales);      /* fails: cities has no 'amount' */

    df_free(sales);
    df_free(cities);
    return 0;
}
