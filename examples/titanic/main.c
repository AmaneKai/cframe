#define DF_IMPLEMENTATION
#include "../../df.h"
#include <stdio.h>
#include <string.h>

int main() 
{
    const char *file_path = "build_titanic.csv";
    df_t *df = df_read_csv(file_path);
    if (!df) {
        printf("Failed to read %s\n", file_path);
        return 1;
    }

    df_print(df, 6);
    printf("\n");
    df_describe(df);

    return 0;
}
