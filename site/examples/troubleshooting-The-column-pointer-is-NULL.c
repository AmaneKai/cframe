#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>
#include <string.h>

int main(void)
{
    const char *text = "qty\n5\n";
    df_t *df = df_read_csv_mem(text, strlen(text));

    int *qty = df_col(df, "qty", int);
    if (!qty)
        puts(df_error());

    int64_t *right = df_col(df, "qty", int64_t);
    printf("qty = %lld\n", (long long)right[0]);
    df_free(df);
    return 0;
}
