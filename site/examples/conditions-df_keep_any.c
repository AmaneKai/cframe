#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    df_t *df = df_from(
        df_series("name",  char *, "Ann", "Ben", "Cal"),
        df_series("sibsp", int,     1,     0,     0),
        df_series("parch", int,     0,     0,     2));

    /* keep the rows with sibsp > 0 or parch > 0 */
    df_keep_any(df, df_when("sibsp", DF_GT, 0),
                    df_when("parch", DF_GT, 0));

    df_print(df, 0);
    df_free(df);
    return 0;
}
