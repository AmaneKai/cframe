#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>
#include <string.h>

int main(void)
{
    const char *text = "x,y\n1,2.5\n3,4\n";
    df_t *df = df_read_csv_mem(text, strlen(text));
    df_print(df, 0);
    df_free(df);
    return 0;
}
