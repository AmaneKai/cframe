#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    df_t *users = df_from(df_series("id", int, 1, 2, 3));
    df_t *orders = df_from(df_series("id", int, 1, 3), df_series("total", int, 50, 20));

    df_t *j = df_join(users, orders, "id", DF_JOIN_LEFT);
    int *total = df_col(j, "total", int);
    df_filter(j, i, df_is_null(total, i));
    df_select(j, "id");
    df_print(j, 0);

    df_free(j);
    df_free(users);
    df_free(orders);
    return 0;
}
