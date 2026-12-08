#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>
#include <string.h>

int main(void)
{
    const char *text = "a,b,c\n1,1.5,x\n";
    df_t *df = df_read_csv_mem(text, strlen(text));
    const char *names[] = { "a", "b", "c" };

    for (int i = 0; i < 3; i++) {
        const char *type = "other";
        if (df_col(df, names[i], int64_t))     type = "int64_t";
        else if (df_col(df, names[i], double)) type = "double";
        else if (df_col(df, names[i], char *)) type = "char *";
        printf("%s is %s\n", names[i], type);
    }
    df_free(df);
    return 0;
}
