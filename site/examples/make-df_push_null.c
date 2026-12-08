#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    char **name = NULL;
    df_push(name, "ann");
    df_push_null(name);
    printf("%zu rows, %zu null\n", df_len(name), df_null_count(name));
    df_col_free(name);
    return 0;
}
