#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    df_t *df = df_from(
        df_series("name", char *, "ann", "bob"),
        df_series("age",  int,     31,    DF_NULL));

    char **name = df_col(df, "name", char *);
    int *age = df_col(df, "age", int);

    for (size_t i = 0; i < df_nrows(df); i++) {
        if (df_is_null(age, i))
            printf("%s: age unknown\n", name[i]);
        else
            printf("%s: %d\n", name[i], age[i]);
    }
    df_free(df);
    return 0;
}
