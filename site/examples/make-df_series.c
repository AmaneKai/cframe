#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    int64_t *age = df_series("age", int64_t, 25, DF_NULL, 19);

    printf("name = %s\n", df_col_name(age));
    printf("length = %zu, nulls = %zu\n", df_len(age), df_null_count(age));
    df_col_free(age);
    return 0;
}
