#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>
#include <string.h>

int main(void)
{
    const char *text = "\"id\",\"price\"\n\"1\",\"2.50\"\n";
    df_t *df = df_read_csv_mem_opts(text, strlen(text),
                                    (df_csv_opts){ .infer_quoted = true });
    printf("id is int64: %d\n", df_col(df, "id", int64_t) != NULL);
    printf("price is double: %d\n", df_col(df, "price", double) != NULL);
    df_free(df);
    return 0;
}
