/*
 * Fuzz test for the two file readers: damaged and random input must fail or
 * load, never crash, read out of bounds or leak.
 *
 *     make fuzz                    random mutations of the files in tests/data
 *     make fuzz FUZZ_ROUNDS=1000000
 *
 * With libFuzzer (clang on Linux):
 *     clang -std=c11 -g -fsanitize=fuzzer,address,undefined -DDF_LIBFUZZER \
 *           -I. tests/fuzz.c -o build_fuzz && ./build_fuzz
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static long live_blocks = 0;
static void *f_malloc(size_t n)            { void *p = malloc(n);     if (p) live_blocks++; return p; }
static void *f_calloc(size_t n, size_t sz) { void *p = calloc(n, sz); if (p) live_blocks++; return p; }
static void *f_realloc(void *p, size_t n)  { void *q = realloc(p, n); if (q && !p) live_blocks++; return q; }
static void  f_free(void *p)               { if (p) live_blocks--; free(p); }

#define DF_MALLOC(sz)      f_malloc(sz)
#define DF_REALLOC(p, sz)  f_realloc((p), (sz))
#define DF_CALLOC(n, sz)   f_calloc((n), (sz))
#define DF_FREE(p)         f_free(p)
#define DF_IMPLEMENTATION
#include "df.h"

/* The first byte chooses the reader and its options. */
int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    if (size < 2)
        return 0;

    uint8_t mode = data[0];
    const void *body = data + 1;
    size_t n = size - 1;
    df_t *df;

    if (mode & 1) {
        df_parquet_opts o = { .max_rows = (mode & 2) ? 7u : 0u,
                              .where = (mode & 4) ? DF_WHERE(df_when("n", DF_GE, 40)) : NULL };
        df = df_read_parquet_mem(body, n, o);
    } else {
        df_csv_opts o = {
            .delim = (mode & 2) ? ';' : ',',
            .skip_space = (mode & 4) != 0,
            .infer_quoted = (mode & 8) != 0,
            .max_rows = (mode & 16) ? 3u : 0u,
            .usecols = (mode & 32) ? DF_COLS("a") : NULL,
            .types = (mode & 64) ? DF_TYPES({"a", DF_CSV_DATETIME}) : NULL,
            .skip_rows = (mode & 128) ? 1u : 0u,
            .where = (mode & 6) == 6 ? DF_WHERE(df_when("b", DF_GT, 0)) : NULL,
        };
        df = df_read_csv_mem_opts((const char *)body, n, o);
    }

    df_free(df);
    if (live_blocks != 0) {
        fprintf(stderr, "leak: %ld blocks\n", live_blocks);
        abort();
    }
    return 0;
}

#ifndef DF_LIBFUZZER

typedef struct { unsigned char *data; size_t len; } seed_t;

/* A small generator of our own, so every platform runs the same inputs. */
static uint64_t state = 88172645463325252ULL;
static size_t pick(size_t n)
{
    state ^= state << 13;
    state ^= state >> 7;
    state ^= state << 17;
    return (size_t)(state % n);
}

static seed_t seed_file(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) {
        fprintf(stderr, "cannot open %s (run from the repository root)\n", path);
        exit(1);
    }
    seed_t s = { (unsigned char *)malloc(65536), 0 };
    s.data[0] = 1;                                  /* mode: Parquet */
    s.len = 1 + fread(s.data + 1, 1, 65535, f);
    fclose(f);
    return s;
}

static seed_t seed_text(const char *text)
{
    seed_t s = { (unsigned char *)malloc(strlen(text) + 1), strlen(text) + 1 };
    s.data[0] = 0;                                  /* mode: CSV */
    memcpy(s.data + 1, text, s.len - 1);
    return s;
}

int main(int argc, char **argv)
{
    long rounds = argc > 1 ? atol(argv[1]) : 100000;
    seed_t seeds[] = {
        seed_file("tests/data/types_snappy.parquet"),
        seed_file("tests/data/types_v2.parquet"),
        seed_file("tests/data/delta.parquet"),
        seed_file("tests/data/int96.parquet"),
        seed_file("tests/data/wide_decimal.parquet"),
        seed_file("tests/data/nested.parquet"),
        seed_file("tests/data/groups.parquet"),
        seed_text("a,b,c\n1,2.5,x\n-0,,\"q\"\"q\"\r\nfoo,1e3,\"\"\n"),
        seed_text("\xEF\xBB\xBF" "a;b\n2026-01-02 03:04:05;NA\n\n9223372036854775808;inf\n"),
        seed_text("a\n1\n2\n\n\"line\nbreak\"\n  4  \n12345678901234567.5\n"),
    };
    size_t nseeds = sizeof(seeds) / sizeof(*seeds);
    static const char alphabet[] = "a1,;\"\n\r .-+eE:0inf\0\xff";

    for (long k = 0; k < rounds; k++) {
        seed_t s = seeds[pick(nseeds)];
        size_t len = s.len;
        /* An exact-size copy lets the sanitizer see a read past the end. */
        if (pick(4) == 0)
            len = 1 + pick(s.len);
        unsigned char *copy = (unsigned char *)malloc(len);
        memcpy(copy, s.data, len);

        if (copy[0] == 0)
            copy[0] = (unsigned char)(pick(128) * 2);        /* CSV options */
        else
            copy[0] = (unsigned char)(1 + 2 * pick(4));      /* Parquet: max_rows, where */

        for (size_t m = pick(8); m > 0 && len > 1; m--) {
            size_t at = 1 + pick(len - 1);
            switch (pick(4)) {
            case 0:  copy[at] ^= (unsigned char)(1u << pick(8)); break;
            case 1:  copy[at] = (unsigned char)pick(256); break;
            case 2:  copy[at] = (unsigned char)alphabet[pick(sizeof(alphabet) - 1)]; break;
            default: if (len > 9) copy[len - 9 - pick(len < 80 ? len - 9 : 64)] = (unsigned char)pick(256);
            }                                                /* the last case hits a Parquet footer */
        }

        LLVMFuzzerTestOneInput(copy, len);
        free(copy);
    }

    for (size_t i = 0; i < nseeds; i++)
        free(seeds[i].data);
    printf("fuzz: %ld inputs, no crash and no leak\n", rounds);
    return 0;
}

#endif /* DF_LIBFUZZER */
