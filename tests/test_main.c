#define DF_IMPLEMENTATION
#include "df.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

int main(void)
{
    char   **names  = NULL;
    int64_t *ages   = NULL;
    double  *scores = NULL;

    df_push_str(names, "alice");        df_push(ages, 25);   df_push(scores, 95.50);
    df_push_str(names, "bob");          df_push_null(ages);  df_push(scores, 88.00);
    df_push_str(names, "charlie 東京"); df_push(ages, 19);   df_push(scores, 91.25);
    df_push_str(names, "diana");        df_push(ages, 28);   df_push(scores, 0.00);

    df_t *df = df_new();
    df_add(df, "name",  names);
    df_add(df, "age",   ages);
    df_add(df, "score", scores);

    assert(df_nrows(df) == 4);

    df_print(df, 10);

    df_free(df);
    printf("df_print test passed!\n");
    return 0;
}
