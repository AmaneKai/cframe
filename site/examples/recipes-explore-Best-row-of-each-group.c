#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>
#include <string.h>

int main(void)
{
    df_t *df = df_from(
        df_series("name",  char *,  "ann", "bob", "cat", "dan", "eve"),
        df_series("team",  char *,  "red", "blue", "red", "blue", "red"),
        df_series("score", int64_t,  70,    90,     85,    90,     DF_NULL));

    df_sort_by(df, df_asc("team"), df_desc("score"));
    char **team = df_col(df, "team", char *);

    bool *first = NULL;
    for (size_t i = 0; i < df_nrows(df); i++)
        df_push(first, i == 0 || strcmp(team[i], team[i - 1]) != 0);

    df_filter(df, i, first[i]);
    df_print(df, 0);
    df_col_free(first);
    df_free(df);
    return 0;
}
