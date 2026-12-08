#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    double *score = NULL;
    df_push(score, 91.0);
    df_push(score, 77.5);

    df_t *df = df_new();
    df_add(df, "score", score);         /* df owns the column now */
    df_print(df, 0);
    df_free(df);
    return 0;
}
