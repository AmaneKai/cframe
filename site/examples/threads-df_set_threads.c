#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    /* Without DF_THREADS, CFrames always uses one thread. */
    df_set_threads(4);
    printf("%d\n", df_threads());
    return 0;
}
