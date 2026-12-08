#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    df_t *df = df_from(
        df_series("name", char *, "ann", DF_NULL),
        df_series("age",  int,     30,    DF_NULL));
    char **name = df_col(df, "name", char *);
    int *age = df_col(df, "age", int);

    df_set(name, 1, "bob");
    df_set(age, 1, 41);
    df_set(age, 0, DF_NULL);
    df_print(df, 0);
    df_free(df);
    return 0;
}
