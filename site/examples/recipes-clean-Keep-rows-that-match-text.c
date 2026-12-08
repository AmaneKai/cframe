#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>
#include <string.h>

int main(void)
{
    df_t *df = df_from(df_series("email", char *,
        "ann@example.com", "bob@test.org", DF_NULL));
    char **email = df_col(df, "email", char *);

    df_filter(df, i, !df_is_null(email, i) && strstr(email[i], "@example."));
    df_print(df, 0);
    df_free(df);
    return 0;
}
