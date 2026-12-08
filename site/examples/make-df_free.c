#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    df_t *df = df_from(df_series("name", char *, "ann", "bob"));
    df_free(df);
    df_free(NULL);               /* does nothing */
    puts("freed");
    return 0;
}
