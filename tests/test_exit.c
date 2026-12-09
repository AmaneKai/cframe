/* DF_EXIT_ON_ERROR: success does not stop the program, a failure does. */
#define DF_EXIT_ON_ERROR
#define DF_IMPLEMENTATION
#include "df.h"
#include <stdio.h>
#include <stdlib.h>

static bool expected = false;

/* Runs when the library calls exit. _Exit sets the result of the test. */
static void on_exit_check(void)
{
    if (!expected) {
        puts("exit test: stopped too early");
        fflush(stdout);
        _Exit(1);
    }
    puts("exit test passed: a failed read ends the program.");
    fflush(stdout);
    _Exit(0);
}

int main(void)
{
    atexit(on_exit_check);

    /* A file shorter than the Parquet magic number is still a good CSV file. */
    FILE *f = fopen("build_exit.csv", "wb");
    fputs("a\n1", f);
    fclose(f);
    df_t *df = df_read("build_exit.csv");
    remove("build_exit.csv");
    if (df_nrows(df) != 1)
        _Exit(1);

    /* Calls that succeed must not stop the program. */
    df_window(df, "n", df_row_number(), NULL);
    df_window(df, "total", df_cumsum("a"), DF_COLS("a"));
    df_sort(df, "a", DF_DESC);
    df_t *g = df_summarize(df, DF_COLS("a"), df_count("rows"));
    df_free(g);
    df_free(df);

    expected = true;
    df = df_read_csv("build_no_such_file.csv");

    puts("exit test: the program kept running after a failure");
    fflush(stdout);
    _Exit(1);
}
