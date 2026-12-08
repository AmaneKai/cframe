#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    df_t *people = df_from(
        df_series("id",   int,    1,     2,     3),
        df_series("name", char *, "ann", "bob", "cat"));
    df_t *cities = df_from(
        df_series("id",   int,    1,       3),
        df_series("city", char *, "Tokyo", "Kyoto"));

    df_t *inner = df_join(people, cities, "id", DF_JOIN_INNER);
    df_t *left = df_join(people, cities, "id", DF_JOIN_LEFT);
    df_print(inner, 0);
    df_print(left, 0);

    df_free(inner);
    df_free(left);
    df_free(people);
    df_free(cities);
    return 0;
}
