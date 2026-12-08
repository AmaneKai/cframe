#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>

int main(void)
{
    df_t *a = df_from(df_series("id", int, 1, 2), df_series("name", char *, "ann", "bob"));
    df_t *b = df_from(df_series("id", int, 3),    df_series("name", char *, "cat"));

    int *id = NULL;
    char **name = NULL;
    df_t *parts[] = { a, b };
    for (int p = 0; p < 2; p++) {
        int *src_id = df_col(parts[p], "id", int);
        char **src_name = df_col(parts[p], "name", char *);
        for (size_t i = 0; i < df_nrows(parts[p]); i++) {
            df_push(id, src_id[i]);
            df_push(name, src_name[i]);
        }
    }

    df_t *all = df_new();
    df_add(all, "id", id);
    df_add(all, "name", name);
    df_print(all, 0);
    df_free(all);
    df_free(a);
    df_free(b);
    return 0;
}
