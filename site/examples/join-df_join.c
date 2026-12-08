#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    df_t *people = df_from(
        df_series("id",   int,    1,     2,     3),
        df_series("name", char *, "ann", "bob", "cat"));
    df_t *cities = df_from(
        df_series("id",   int,    1,       3,       4),
        df_series("city", char *, "Tokyo", "Kyoto", "Nara"));

    const char *label[] = { "inner", "left", "right", "outer", "semi", "anti" };
    for (int how = DF_JOIN_INNER; how <= DF_JOIN_ANTI; how++) {
        df_t *j = df_join(people, cities, "id", (df_join_how)how);
        printf("%s\n", label[how]);
        df_print(j, 0);
        df_free(j);
    }

    df_free(people);
    df_free(cities);
    return 0;
}
