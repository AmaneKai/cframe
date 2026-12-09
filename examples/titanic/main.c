/* Any failure prints its message and ends the program, so nothing needs a check. */
#define DF_EXIT_ON_ERROR
#define DF_IMPLEMENTATION
#include "../../df.h"
#include <stdio.h>
#include <string.h>

int main(void)
{
    df_t *df = df_read_csv("titanic.csv");

    /* df_filter: all of these must hold */
    df_t *males = df_clone(df);
    char **sex = df_require_col(males, "sex", char *);
    df_filter(males, i, sex[i] && strcmp(sex[i], "male") == 0);
    printf("Males\n");
    df_print(males, 6);

    /* df_filter with ||: at least one must hold */
    df_t *family = df_clone(df);
    int64_t *sibsp = df_require_col(family, "sibsp", int64_t);
    int64_t *parch = df_require_col(family, "parch", int64_t);
    df_filter(family, i, (!df_is_null(sibsp, i) && sibsp[i] > 0)
                      || (!df_is_null(parch, i) && parch[i] > 0));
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
