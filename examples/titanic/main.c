/* Any failure prints its message and ends the program, so nothing needs a check. */
#define DF_EXIT_ON_ERROR
#define DF_IMPLEMENTATION
#include "../../df.h"
#include <stdio.h>

int main(void)
{
    df_t *df = df_read_csv("titanic.csv");

    /* df_keep_where: columns compared to fixed values, all must hold */
    df_t *males = df_clone(df);
    df_keep_where(males, df_when_text("sex", DF_EQ, "male"));
    printf("Males\n");
    df_print(males, 6);

    /* df_keep_any: at least one must hold */
    df_t *family = df_clone(df);
    df_keep_any(family, df_when("sibsp", DF_GT, 0),
                        df_when("parch", DF_GT, 0));
    printf("\nTravelling with family\n");
    df_print(family, 6);

    /* df itself still has every row */
    printf("\nEveryone\n");
    df_describe(df);

    df_free(family);
    df_free(males);
    df_free(df);
    return 0;
}
