#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    df_t *sales = df_from(
        df_series("city", char *, "Tokyo", "Tokyo"),
        df_series("year", int,     2025,    2026),
        df_series("sold", int,     10,      30));
    df_t *plan = df_from(
        df_series("city", char *, "Tokyo"),
        df_series("year", int,     2026),
        df_series("goal", int,     25));

    df_t *both = df_join_on(sales, plan, DF_COLS("city", "year"), DF_JOIN_INNER);
    df_print(both, 0);
    df_free(both);
    df_free(sales);
    df_free(plan);
    return 0;
}
