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

enum { FUZZ_MAX_ALLOC = 32 * 1024 * 1024 };

static long live_blocks = 0;

static void *f_malloc(size_t n)
{
    if (n > FUZZ_MAX_ALLOC)
        return NULL;
    void *p = malloc(n);
    if (p)
        live_blocks++;
    return p;
}

static void *f_calloc(size_t n, size_t sz)
{
    if (sz && n > FUZZ_MAX_ALLOC / sz)
        return NULL;
    void *p = calloc(n, sz);
    if (p)
        live_blocks++;
    return p;
}

static void *f_realloc(void *p, size_t n)
{
    if (n > FUZZ_MAX_ALLOC)
        return NULL;
    void *q = realloc(p, n);
    if (q && !p)
        live_blocks++;
    return q;
}

static void f_free(void *p)
{
    if (p)
        live_blocks--;
    free(p);
}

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
        const df_cond *wheres[8] = {
            NULL,
            DF_WHERE(df_when("n", DF_GE, 40)),
            DF_WHERE(df_when("i32", DF_GT, 5000)),
            DF_WHERE(df_when_datetime("ms", DF_GT, ((df_datetime){ 3600000000LL }))),
            DF_WHERE(df_when("f64", DF_GE, 1.5)),
            DF_WHERE(df_when_date("d", DF_GE, df_date_ymd(2026, 1, 15))),
            DF_WHERE(df_when_text("s", DF_EQ, "Tokyo")),
            DF_WHERE(df_when("x", DF_GE, 1)),
        };
        const char *const *usecols[8] = {
            NULL,
            DF_COLS("x"),
            DF_COLS("s", "i32"),
            DF_COLS("n", "s"),
            DF_COLS("b", "f64", "dec"),
            DF_COLS("d"),
            DF_COLS("s"),
            DF_COLS("b"),
        };
        df_parquet_opts o = {
            .usecols = usecols[(mode >> 5) & 7],
            .max_rows = (mode & 2) ? 7u : 0u,
            .where = wheres[(mode >> 2) & 7],
        };
        df = df_read_parquet_mem(body, n, o);
    } else {
        df_csv_opts o = {
            .delim = (mode & 2) ? ';' : ',',
            .skip_space = (mode & 4) != 0,
            .infer_quoted = (mode & 8) != 0,
            .max_rows = (mode & 16) ? 3u : 0u,
            .usecols = (mode & 32) ? DF_COLS("a") : NULL,
            .types = (mode & 64) ? DF_TYPES({"a", (mode & 128) ? DF_CSV_DATE : DF_CSV_DATETIME})
                                 : NULL,
            .drop_fraction = (mode & 16) != 0,
            .skip_rows = (mode & 128) ? 1u : 0u,
            .where = (mode & 6) == 6 ? DF_WHERE(df_when("b", DF_GT, 0)) : NULL,
        };
        df = df__read_csv_mem_opts((const char *)body, n, o);
    }

    df_free(df);
    if (live_blocks != 0) {
        fprintf(stderr, "leak: %ld blocks\n", live_blocks);
        abort();
    }
    return 0;
}

#ifndef DF_LIBFUZZER

typedef struct {
    unsigned char *data;
    size_t         len;
    bool           prefer_x;   /* nested seed: bias usecols("x") so pages decode */
} seed_t;

/* A small generator of our own, so every platform runs the same inputs. */
static uint64_t state = 88172645463325252ULL;

static size_t pick(size_t n)
{
    state ^= state << 13;
    state ^= state >> 7;
    state ^= state << 17;
    return (size_t)(state % n);
}

static uint32_t read_le32(const unsigned char *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8
         | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static void write_le32(unsigned char *p, uint32_t v)
{
    p[0] = (unsigned char)v;
    p[1] = (unsigned char)(v >> 8);
    p[2] = (unsigned char)(v >> 16);
    p[3] = (unsigned char)(v >> 24);
}

/* ==================== Minimal Parquet seed builder ==================== */

typedef struct {
    unsigned char *data;
    size_t         len;
    size_t         cap;
} fbuf_t;

static void fbuf_grow(fbuf_t *b, size_t extra)
{
    if (b->len + extra <= b->cap)
        return;
    size_t cap = b->cap ? b->cap : 256;
    while (cap < b->len + extra)
        cap *= 2;
    unsigned char *p = (unsigned char *)realloc(b->data, cap);
    if (!p) {
        fprintf(stderr, "out of memory building fuzz seed\n");
        exit(1);
    }
    b->data = p;
    b->cap = cap;
}

static void fbuf_put(fbuf_t *b, unsigned char x)
{
    fbuf_grow(b, 1);
    b->data[b->len++] = x;
}

static void fbuf_puts(fbuf_t *b, const void *p, size_t n)
{
    fbuf_grow(b, n);
    if (n)
        memcpy(b->data + b->len, p, n);
    b->len += n;
}

static void fbuf_le32(fbuf_t *b, uint32_t v)
{
    unsigned char tmp[4];
    write_le32(tmp, v);
    fbuf_puts(b, tmp, 4);
}

static void fbuf_varint(fbuf_t *b, uint64_t v)
{
    for (;;) {
        unsigned char byte = (unsigned char)(v & 0x7Fu);
        v >>= 7;
        fbuf_put(b, v ? (unsigned char)(byte | 0x80u) : byte);
        if (!v)
            break;
    }
}

static void fbuf_zigzag(fbuf_t *b, int64_t v)
{
    uint64_t u = ((uint64_t)v << 1) ^ (uint64_t)(v < 0 ? -1 : 0);
    fbuf_varint(b, u);
}

static void ft_hdr(fbuf_t *b, int *last, int id, int type)
{
    int delta = id - *last;
    if (delta > 0 && delta <= 15) {
        fbuf_put(b, (unsigned char)((delta << 4) | type));
    } else {
        fbuf_put(b, (unsigned char)type);
        fbuf_zigzag(b, id);
    }
    *last = id;
}

static void ft_i32(fbuf_t *b, int *last, int id, int64_t v)
{
    ft_hdr(b, last, id, 5);
    fbuf_zigzag(b, v);
}

static void ft_i64(fbuf_t *b, int *last, int id, int64_t v)
{
    ft_hdr(b, last, id, 6);
    fbuf_zigzag(b, v);
}

static void ft_bin(fbuf_t *b, int *last, int id, const void *p, size_t n)
{
    ft_hdr(b, last, id, 8);
    fbuf_varint(b, n);
    fbuf_puts(b, p, n);
}

static void ft_str(fbuf_t *b, int *last, int id, const char *s)
{
    ft_bin(b, last, id, s, strlen(s));
}

static void ft_struct(fbuf_t *b, int *last, int id, const fbuf_t *inner)
{
    ft_hdr(b, last, id, 12);
    fbuf_puts(b, inner->data, inner->len);
}

static void ft_list(fbuf_t *b, int *last, int id, int etype, size_t n)
{
    ft_hdr(b, last, id, 9);
    if (n < 15) {
        fbuf_put(b, (unsigned char)((n << 4) | etype));
    } else {
        fbuf_put(b, (unsigned char)(0xF0u | (unsigned)etype));
        fbuf_varint(b, n);
    }
}

static void fpq_page_hdr(fbuf_t *out, int type, size_t len, int64_t nvals, int enc)
{
    fbuf_t det = {0};
    int last = 0;
    ft_i32(&det, &last, 1, nvals);
    ft_i32(&det, &last, 2, enc);
    if (type == 0) {
        ft_i32(&det, &last, 3, 3);
        ft_i32(&det, &last, 4, 3);
    }
    fbuf_put(&det, 0);

    fbuf_t ph = {0};
    last = 0;
    ft_i32(&ph, &last, 1, type);
    ft_i32(&ph, &last, 2, (int64_t)len);
    ft_i32(&ph, &last, 3, (int64_t)len);
    ft_struct(&ph, &last, type == 2 ? 7 : 5, &det);
    fbuf_put(&ph, 0);

    fbuf_puts(out, ph.data, ph.len);
    free(det.data);
    free(ph.data);
}

static fbuf_t fpq_chunk_meta(int ptype, int64_t nvals, size_t dict_off, size_t data_off,
                             size_t comp_sz, bool has_dict, const int32_t *stats_minmax)
{
    fbuf_t cm = {0};
    int last = 0;
    ft_i32(&cm, &last, 1, ptype);
    ft_i32(&cm, &last, 4, 0); /* UNCOMPRESSED */
    ft_i64(&cm, &last, 5, nvals);
    ft_i64(&cm, &last, 7, (int64_t)comp_sz);
    ft_i64(&cm, &last, 9, (int64_t)data_off);
    if (has_dict)
        ft_i64(&cm, &last, 11, (int64_t)dict_off);
    if (stats_minmax) {
        unsigned char lo[4], hi[4];
        write_le32(lo, (uint32_t)stats_minmax[0]);
        write_le32(hi, (uint32_t)stats_minmax[1]);
        fbuf_t st = {0};
        int sl = 0;
        ft_bin(&st, &sl, 5, hi, 4);
        ft_bin(&st, &sl, 6, lo, 4);
        fbuf_put(&st, 0);
        ft_struct(&cm, &last, 12, &st);
        free(st.data);
    }
    fbuf_put(&cm, 0);

    fbuf_t cc = {0};
    last = 0;
    ft_i64(&cc, &last, 2, (int64_t)(has_dict ? dict_off : data_off));
    ft_struct(&cc, &last, 3, &cm);
    fbuf_put(&cc, 0);
    free(cm.data);
    return cc;
}

static seed_t fpq_finish_seed(const fbuf_t *body, const fbuf_t *footer)
{
    fbuf_t out = {0};
    fbuf_put(&out, 1); /* mode: Parquet */
    fbuf_puts(&out, body->data, body->len);
    fbuf_puts(&out, footer->data, footer->len);
    fbuf_le32(&out, (uint32_t)footer->len);
    fbuf_puts(&out, "PAR1", 4);
    return (seed_t){ out.data, out.len, false };
}

static void fpq_plain_str(fbuf_t *b, const char *s)
{
    uint32_t n = (uint32_t)strlen(s);
    fbuf_le32(b, n);
    fbuf_puts(b, s, n);
}

/* Built-in seed 1: two row groups with dictionary strings (incl. unused entry) + PLAIN strings. */
static seed_t seed_pq_multi_rg_dict(void)
{
    fbuf_t body = {0};
    fbuf_puts(&body, "PAR1", 4);

    /* RG 0, col "s": dict ["Tokyo", "unused", "Osaka"], data [0, NULL, 2] */
    size_t s0_dict = body.len;
    fbuf_t dp = {0};
    fpq_plain_str(&dp, "Tokyo");
    fpq_plain_str(&dp, "unused");
    fpq_plain_str(&dp, "Osaka");
    fpq_page_hdr(&body, 2, dp.len, 3, 0);
    fbuf_puts(&body, dp.data, dp.len);
    free(dp.data);

    size_t s0_data = body.len;
    fbuf_t p0 = {0};
    fbuf_le32(&p0, 2);
    fbuf_put(&p0, 0x03); /* bit-packed 1 group */
    fbuf_put(&p0, 0x05); /* defs: 1, 0, 1 */
    fbuf_put(&p0, 2);    /* bit_width = 2 */
    fbuf_put(&p0, 0x03); /* bit-packed 1 group */
    fbuf_put(&p0, 0x08); /* indices: 0, 2 */
    fbuf_put(&p0, 0x00);
    fpq_page_hdr(&body, 0, p0.len, 3, 8);
    fbuf_puts(&body, p0.data, p0.len);
    free(p0.data);
    size_t s0_sz = body.len - s0_dict;

    /* RG 0, col "x": INT32 [10, 20, 30] */
    size_t x0_off = body.len;
    fbuf_t x0 = {0};
    fbuf_le32(&x0, 10);
    fbuf_le32(&x0, 20);
    fbuf_le32(&x0, 30);
    fpq_page_hdr(&body, 0, x0.len, 3, 0);
    fbuf_puts(&body, x0.data, x0.len);
    free(x0.data);
    size_t x0_sz = body.len - x0_off;

    /* RG 1, col "s": PLAIN ["unused", "Tokyo"] */
    size_t s1_off = body.len;
    fbuf_t s1p = {0};
    fbuf_le32(&s1p, 2);
    fbuf_put(&s1p, 0x04); /* RLE count=2 */
    fbuf_put(&s1p, 0x01); /* present */
    fpq_plain_str(&s1p, "unused");
    fpq_plain_str(&s1p, "Tokyo");
    fpq_page_hdr(&body, 0, s1p.len, 2, 0);
    fbuf_puts(&body, s1p.data, s1p.len);
    free(s1p.data);
    size_t s1_sz = body.len - s1_off;

    /* RG 1, col "x": INT32 [40, 50] */
    size_t x1_off = body.len;
    fbuf_t x1 = {0};
    fbuf_le32(&x1, 40);
    fbuf_le32(&x1, 50);
    fpq_page_hdr(&body, 0, x1.len, 2, 0);
    fbuf_puts(&body, x1.data, x1.len);
    free(x1.data);
    size_t x1_sz = body.len - x1_off;

    int32_t st0[2] = { 10, 30 }, st1[2] = { 40, 50 };
    fbuf_t c00 = fpq_chunk_meta(6, 3, s0_dict, s0_data, s0_sz, true, NULL);
    fbuf_t c01 = fpq_chunk_meta(1, 3, 0, x0_off, x0_sz, false, st0);
    fbuf_t c10 = fpq_chunk_meta(6, 2, 0, s1_off, s1_sz, false, NULL);
    fbuf_t c11 = fpq_chunk_meta(1, 2, 0, x1_off, x1_sz, false, st1);

    fbuf_t rg0 = {0}, rg1 = {0};
    int last = 0;
    ft_list(&rg0, &last, 1, 12, 2);
    fbuf_puts(&rg0, c00.data, c00.len);
    fbuf_puts(&rg0, c01.data, c01.len);
    ft_i64(&rg0, &last, 3, 3);
    fbuf_put(&rg0, 0);

    last = 0;
    ft_list(&rg1, &last, 1, 12, 2);
    fbuf_puts(&rg1, c10.data, c10.len);
    fbuf_puts(&rg1, c11.data, c11.len);
    ft_i64(&rg1, &last, 3, 2);
    fbuf_put(&rg1, 0);

    fbuf_t e0 = {0}, e1 = {0}, e2 = {0};
    last = 0; ft_str(&e0, &last, 4, "schema"); ft_i32(&e0, &last, 5, 2); fbuf_put(&e0, 0);
    last = 0; ft_i32(&e1, &last, 1, 6); ft_i32(&e1, &last, 3, 1); ft_str(&e1, &last, 4, "s");
    ft_i32(&e1, &last, 6, 0); fbuf_put(&e1, 0);
    last = 0; ft_i32(&e2, &last, 1, 1); ft_i32(&e2, &last, 3, 0); ft_str(&e2, &last, 4, "x");
    fbuf_put(&e2, 0);

    fbuf_t footer = {0};
    last = 0;
    ft_i32(&footer, &last, 1, 1);
    ft_list(&footer, &last, 2, 12, 3);
    fbuf_puts(&footer, e0.data, e0.len);
    fbuf_puts(&footer, e1.data, e1.len);
    fbuf_puts(&footer, e2.data, e2.len);
    ft_i64(&footer, &last, 3, 5);
    ft_list(&footer, &last, 4, 12, 2);
    fbuf_puts(&footer, rg0.data, rg0.len);
    fbuf_puts(&footer, rg1.data, rg1.len);
    fbuf_put(&footer, 0);

    seed_t s = fpq_finish_seed(&body, &footer);
    free(c00.data); free(c01.data); free(c10.data); free(c11.data);
    free(rg0.data); free(rg1.data);
    free(e0.data); free(e1.data); free(e2.data);
    free(body.data); free(footer.data);
    return s;
}

/* Built-in seed 2: BYTE_ARRAY decimals (with nulls) + scale-35 FIXED_LEN_BYTE_ARRAY decimal. */
static seed_t seed_pq_byte_array_decimal(void)
{
    static const unsigned char be_zero[16] = { 0 };
    static const unsigned char be_pos1[16] = {
        0x00, 0x00, 0x31, 0x4d, 0xc6, 0x44, 0x8d, 0x93,
        0x38, 0xc1, 0x5b, 0x0a, 0x00, 0x00, 0x00, 0x00
    };
    static const unsigned char be_neg1[16] = {
        0xff, 0xff, 0xce, 0xb2, 0x39, 0xbb, 0x72, 0x6c,
        0xc7, 0x3e, 0xa4, 0xf6, 0x00, 0x00, 0x00, 0x00
    };
    static const unsigned char be_v123[16] = {
        0x00, 0x17, 0xb0, 0x5e, 0x42, 0xf0, 0x05, 0xbc,
        0x44, 0xe6, 0xbd, 0xce, 0x00, 0x00, 0x00, 0x00
    };

    fbuf_t body = {0};
    fbuf_puts(&body, "PAR1", 4);

    /* Col "d": OPTIONAL BYTE_ARRAY decimal(9, 2), values [123.45, -1.23, NULL, 0.00] */
    size_t d_off = body.len;
    fbuf_t dp = {0};
    fbuf_le32(&dp, 2);
    fbuf_put(&dp, 0x03); /* bit-packed 1 group */
    fbuf_put(&dp, 0x0B); /* defs: 1, 1, 0, 1 */
    fbuf_le32(&dp, 2); fbuf_put(&dp, 0x30); fbuf_put(&dp, 0x39); /* 12345 */
    fbuf_le32(&dp, 1); fbuf_put(&dp, 0x85);                      /* -123 */
    fbuf_le32(&dp, 1); fbuf_put(&dp, 0x00);                      /* 0 */
    fpq_page_hdr(&body, 0, dp.len, 4, 0);
    fbuf_puts(&body, dp.data, dp.len);
    free(dp.data);
    size_t d_sz = body.len - d_off;

    /* Col "d35": REQUIRED FIXED(16) decimal(38, 35) */
    size_t d35_off = body.len;
    fbuf_t fp = {0};
    fbuf_puts(&fp, be_zero, 16);
    fbuf_puts(&fp, be_pos1, 16);
    fbuf_puts(&fp, be_neg1, 16);
    fbuf_puts(&fp, be_v123, 16);
    fpq_page_hdr(&body, 0, fp.len, 4, 0);
    fbuf_puts(&body, fp.data, fp.len);
    free(fp.data);
    size_t d35_sz = body.len - d35_off;

    fbuf_t c0 = fpq_chunk_meta(6, 4, 0, d_off, d_sz, false, NULL);
    fbuf_t c1 = fpq_chunk_meta(7, 4, 0, d35_off, d35_sz, false, NULL);

    fbuf_t rg = {0};
    int last = 0;
    ft_list(&rg, &last, 1, 12, 2);
    fbuf_puts(&rg, c0.data, c0.len);
    fbuf_puts(&rg, c1.data, c1.len);
    ft_i64(&rg, &last, 3, 4);
    fbuf_put(&rg, 0);

    fbuf_t lt2 = {0}, dec2 = {0}, lt35 = {0}, dec35 = {0};
    last = 0; ft_i32(&dec2, &last, 1, 2); ft_i32(&dec2, &last, 2, 9); fbuf_put(&dec2, 0);
    last = 0; ft_struct(&lt2, &last, 5, &dec2); fbuf_put(&lt2, 0);
    last = 0; ft_i32(&dec35, &last, 1, 35); ft_i32(&dec35, &last, 2, 38); fbuf_put(&dec35, 0);
    last = 0; ft_struct(&lt35, &last, 5, &dec35); fbuf_put(&lt35, 0);

    fbuf_t e0 = {0}, e1 = {0}, e2 = {0};
    last = 0; ft_str(&e0, &last, 4, "schema"); ft_i32(&e0, &last, 5, 2); fbuf_put(&e0, 0);
    last = 0; ft_i32(&e1, &last, 1, 6); ft_i32(&e1, &last, 3, 1); ft_str(&e1, &last, 4, "d");
    ft_i32(&e1, &last, 6, 5); ft_i32(&e1, &last, 7, 2); ft_struct(&e1, &last, 10, &lt2);
    fbuf_put(&e1, 0);
    last = 0; ft_i32(&e2, &last, 1, 7); ft_i32(&e2, &last, 2, 16); ft_i32(&e2, &last, 3, 0);
    ft_str(&e2, &last, 4, "d35"); ft_i32(&e2, &last, 6, 5); ft_i32(&e2, &last, 7, 35);
    ft_struct(&e2, &last, 10, &lt35); fbuf_put(&e2, 0);

    fbuf_t footer = {0};
    last = 0;
    ft_i32(&footer, &last, 1, 1);
    ft_list(&footer, &last, 2, 12, 3);
    fbuf_puts(&footer, e0.data, e0.len);
    fbuf_puts(&footer, e1.data, e1.len);
    fbuf_puts(&footer, e2.data, e2.len);
    ft_i64(&footer, &last, 3, 4);
    ft_list(&footer, &last, 4, 12, 1);
    fbuf_puts(&footer, rg.data, rg.len);
    fbuf_put(&footer, 0);

    seed_t s = fpq_finish_seed(&body, &footer);
    free(dec2.data); free(lt2.data); free(dec35.data); free(lt35.data);
    free(c0.data); free(c1.data); free(rg.data);
    free(e0.data); free(e1.data); free(e2.data);
    free(body.data); free(footer.data);
    return s;
}

/* Built-in seed 3: RLE booleans + w=0 bit-packed dictionary + unknown map<i32,bool>. */
static seed_t seed_pq_rle_bool(void)
{
    fbuf_t body = {0};
    fbuf_puts(&body, "PAR1", 4);

    /* Col "b": OPTIONAL BOOLEAN, 10 rows (8 present, 2 null), RLE enc=3 */
    size_t b_off = body.len;
    fbuf_t bp = {0};
    fbuf_le32(&bp, 3);
    fbuf_put(&bp, 0x05); /* bit-packed 2 groups */
    fbuf_put(&bp, 0xEF); /* rows 0..7: 1,1,1,1,0,1,1,1 */
    fbuf_put(&bp, 0x02); /* rows 8..9: 0,1 */
    fbuf_le32(&bp, 4);   /* RLE boolean stream len = 4 */
    fbuf_put(&bp, 0x08); /* RLE count = 4 */
    fbuf_put(&bp, 0x01); /* value = true */
    fbuf_put(&bp, 0x03); /* bit-packed 1 group */
    fbuf_put(&bp, 0x0A); /* 0,1,0,1 */
    fpq_page_hdr(&body, 0, bp.len, 10, 3);
    fbuf_puts(&body, bp.data, bp.len);
    free(bp.data);
    size_t b_sz = body.len - b_off;

    /* Col "x": REQUIRED INT32, 1-entry dict [42] + w=0 bit-packed 2 groups */
    size_t x_dict = body.len;
    fbuf_t xd = {0};
    fbuf_le32(&xd, 42);
    fpq_page_hdr(&body, 2, xd.len, 1, 0);
    fbuf_puts(&body, xd.data, xd.len);
    free(xd.data);

    size_t x_data = body.len;
    fbuf_t xp = {0};
    fbuf_put(&xp, 0x00); /* bit_width = 0 */
    fbuf_put(&xp, 0x05); /* bit-packed 2 groups (16 vals, 0 payload bytes) */
    fpq_page_hdr(&body, 0, xp.len, 10, 8);
    fbuf_puts(&body, xp.data, xp.len);
    free(xp.data);
    size_t x_sz = body.len - x_dict;

    int32_t stx[2] = { 42, 42 };
    fbuf_t c0 = fpq_chunk_meta(0, 10, 0, b_off, b_sz, false, NULL);
    fbuf_t c1 = fpq_chunk_meta(1, 10, x_dict, x_data, x_sz, true, stx);

    fbuf_t rg = {0};
    int last = 0;
    ft_list(&rg, &last, 1, 12, 2);
    fbuf_puts(&rg, c0.data, c0.len);
    fbuf_puts(&rg, c1.data, c1.len);
    ft_i64(&rg, &last, 3, 10);
    fbuf_put(&rg, 0);

    fbuf_t e0 = {0}, e1 = {0}, e2 = {0};
    last = 0; ft_str(&e0, &last, 4, "schema"); ft_i32(&e0, &last, 5, 2); fbuf_put(&e0, 0);
    last = 0; ft_i32(&e1, &last, 1, 0); ft_i32(&e1, &last, 3, 1); ft_str(&e1, &last, 4, "b");
    fbuf_put(&e1, 0);
    last = 0; ft_i32(&e2, &last, 1, 1); ft_i32(&e2, &last, 3, 0); ft_str(&e2, &last, 4, "x");
    fbuf_put(&e2, 0);

    fbuf_t footer = {0};
    last = 0;
    ft_i32(&footer, &last, 1, 1);
    ft_list(&footer, &last, 2, 12, 3);
    fbuf_puts(&footer, e0.data, e0.len);
    fbuf_puts(&footer, e1.data, e1.len);
    fbuf_puts(&footer, e2.data, e2.len);
    ft_i64(&footer, &last, 3, 10);
    ft_list(&footer, &last, 4, 12, 1);
    fbuf_puts(&footer, rg.data, rg.len);
    /* Unknown field id=99: MAP<I32, BOOL> with 1 entry, exercises Thrift MAP bool skipper. */
    ft_hdr(&footer, &last, 99, 11);
    fbuf_varint(&footer, 1);
    fbuf_put(&footer, (5u << 4) | 2u);
    fbuf_zigzag(&footer, 7);
    fbuf_put(&footer, 1);
    fbuf_put(&footer, 0);

    seed_t s = fpq_finish_seed(&body, &footer);
    free(c0.data); free(c1.data); free(rg.data);
    free(e0.data); free(e1.data); free(e2.data);
    free(body.data); free(footer.data);
    return s;
}

static seed_t seed_file(const char *path, bool prefer_x)
{
    FILE *f = fopen(path, "rb");
    if (!f) {
        fprintf(stderr, "cannot open %s (run from the repository root)\n", path);
        exit(1);
    }
    seed_t s = { (unsigned char *)malloc(65536), 0, prefer_x };
    if (!s.data) {
        fprintf(stderr, "out of memory reading %s\n", path);
        exit(1);
    }
    s.data[0] = 1;                                  /* mode: Parquet */
    s.len = 1 + fread(s.data + 1, 1, 65535, f);
    fclose(f);
    return s;
}

static seed_t seed_text(const char *text)
{
    size_t len = strlen(text) + 1;
    seed_t s = { (unsigned char *)malloc(len), len, false };
    if (!s.data) {
        fprintf(stderr, "out of memory allocating text seed\n");
        exit(1);
    }
    s.data[0] = 0;                                  /* mode: CSV */
    memcpy(s.data + 1, text, len - 1);
    return s;
}

/* Interesting multi-byte varint / integer / Thrift boundary sequences. */
typedef struct {
    const unsigned char *bytes;
    size_t               len;
} pat_t;

static void write_boundary_pattern(unsigned char *dst, size_t max_len)
{
    static const unsigned char p_2g[]   = { 0x80, 0x80, 0x80, 0x80, 0x08 };
    static const unsigned char p_i64m[] = { 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x7F };
    static const unsigned char p_u64m[] = {
        0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x01
    };
    static const unsigned char p_2p62[] = {
        0x82, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0x01
    };
    static const unsigned char p_u32m[] = { 0xFF, 0xFF, 0xFF, 0xFF, 0x0F };
    static const unsigned char p_badv[] = {
        0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80
    };
    static const unsigned char p_leff[] = { 0xFF, 0xFF, 0xFF, 0xFF };
    static const unsigned char p_le7f[] = { 0xFF, 0xFF, 0xFF, 0x7F };
    static const unsigned char p_le80[] = { 0x00, 0x00, 0x00, 0x80 };
    static const unsigned char p_le00[] = { 0x00, 0x00, 0x00, 0x00 };
    static const unsigned char p_mapb[] = { 0x0B, 0xFF, 0x01, 0x11 };
    static const pat_t pats[] = {
        { p_2g, sizeof(p_2g) },     { p_i64m, sizeof(p_i64m) }, { p_u64m, sizeof(p_u64m) },
        { p_2p62, sizeof(p_2p62) }, { p_u32m, sizeof(p_u32m) }, { p_badv, sizeof(p_badv) },
        { p_leff, sizeof(p_leff) }, { p_le7f, sizeof(p_le7f) }, { p_le80, sizeof(p_le80) },
        { p_le00, sizeof(p_le00) }, { p_mapb, sizeof(p_mapb) },
    };

    pat_t p = pats[pick(sizeof(pats) / sizeof(*pats))];
    size_t n = p.len < max_len ? p.len : max_len;
    memcpy(dst, p.bytes, n);
}

static bool has_pq_envelope(const unsigned char *buf, size_t len, size_t *flen_out)
{
    if (len < 13)
        return false;
    if (memcmp(buf + 1, "PAR1", 4) != 0 || memcmp(buf + len - 4, "PAR1", 4) != 0)
        return false;
    uint32_t flen = read_le32(buf + len - 8);
    if ((size_t)flen > len - 13)
        return false;
    *flen_out = (size_t)flen;
    return true;
}

static unsigned char choose_pq_mode(bool prefer_x)
{
    unsigned max_r = (unsigned)pick(2);
    unsigned wh = pick(2) == 0 ? 0u : (unsigned)(1 + pick(7));
    unsigned uc;
    if (prefer_x && pick(4) != 0)
        uc = 1u;                             /* usecols("x"): decode nested.parquet's flat col */
    else
        uc = pick(2) == 0 ? 0u : (unsigned)(1 + pick(7));
    return (unsigned char)(1u | (max_r << 1) | (wh << 2) | (uc << 5));
}

int main(int argc, char **argv)
{
    long rounds = argc > 1 ? atol(argv[1]) : 100000;
    seed_t seeds[] = {
        seed_file("tests/data/types_snappy.parquet", false),
        seed_file("tests/data/types_v2.parquet", false),
        seed_file("tests/data/delta.parquet", false),
        seed_file("tests/data/int96.parquet", false),
        seed_file("tests/data/wide_decimal.parquet", false),
        seed_file("tests/data/nested.parquet", true),
        seed_file("tests/data/groups.parquet", false),
        seed_file("tests/data/times.parquet", false),
        seed_file("tests/data/times_huge.parquet", false),
        seed_pq_multi_rg_dict(),
        seed_pq_byte_array_decimal(),
        seed_pq_rle_bool(),
        seed_text("a,b,c\n1,2.5,x\n-0,,\"q\"\"q\"\r\nfoo,1e3,\"\"\n"),
        seed_text("\xEF\xBB\xBF" "a;b\n2026-01-02 03:04:05;NA\n\n9223372036854775808;inf\n"),
        seed_text("a,b\n2026-01-02 03:04:05.123456,1\n1969-12-31T23:59:59.9999999Z,2\n2026-01-05,3\n"),
        seed_text("a\n1\n2\n\n\"line\nbreak\"\n  4  \n12345678901234567.5\n"),
    };
    size_t nseeds = sizeof(seeds) / sizeof(*seeds);
    static const char alphabet[] = "a1,;\"\n\r .-+eE:0inf\0\xff";

    for (long k = 0; k < rounds; k++) {
        seed_t s = seeds[pick(nseeds)];
        bool is_pq = (s.data[0] & 1) != 0;
        size_t flen = 0;
        bool pq_env = is_pq && has_pq_envelope(s.data, s.len, &flen);
        bool keep_env = false;

        size_t len = s.len;
        unsigned char *copy = NULL;

        if (pq_env) {
            size_t op = pick(10);
            size_t fstart = s.len - 8 - flen;
            size_t data_len = fstart - 5;

            if (op < 2) {
                /* Raw tail truncation. */
                len = 1 + pick(s.len);
                copy = (unsigned char *)malloc(len);
                memcpy(copy, s.data, len);
            } else if (op == 2 && (flen > 1 || data_len > 1)) {
                /* Parquet-aware interior delete keeping PAR1 + valid footer length. */
                bool in_footer = (flen > 1) && (data_len <= 1 || pick(2) == 0);
                size_t reg_start = in_footer ? fstart : 5;
                size_t reg_len = in_footer ? flen : data_len;
                size_t max_del = reg_len < 8 ? reg_len : 8;
                size_t del = 1 + pick(max_del);
                size_t at = reg_start + pick(reg_len - del + 1);
                len = s.len - del;
                copy = (unsigned char *)malloc(len);
                memcpy(copy, s.data, at);
                memcpy(copy + at, s.data + at + del, s.len - at - del);
                if (in_footer) {
                    flen -= del;
                    write_le32(copy + len - 8, (uint32_t)flen);
                }
                keep_env = true;
            } else if (op == 3) {
                /* Parquet-aware interior insert keeping PAR1 + valid footer length. */
                bool in_footer = pick(2) == 0;
                size_t reg_start = in_footer ? fstart : 5;
                size_t reg_len = in_footer ? flen : data_len;
                size_t ins = 1 + pick(8);
                size_t at = reg_start + pick(reg_len + 1);
                len = s.len + ins;
                copy = (unsigned char *)malloc(len);
                memcpy(copy, s.data, at);
                for (size_t j = 0; j < ins; j++)
                    copy[at + j] = (unsigned char)pick(256);
                memcpy(copy + at + ins, s.data + at, s.len - at);
                if (in_footer) {
                    flen += ins;
                    write_le32(copy + len - 8, (uint32_t)flen);
                }
                keep_env = true;
            } else if (op == 4 && flen > 1) {
                /* Footer truncation with updated footer length and intact PAR1. */
                size_t new_flen = pick(flen);
                size_t cut = flen - new_flen;
                len = s.len - cut;
                copy = (unsigned char *)malloc(len);
                memcpy(copy, s.data, fstart + new_flen);
                write_le32(copy + len - 8, (uint32_t)new_flen);
                memcpy(copy + len - 4, "PAR1", 4);
                flen = new_flen;
                keep_env = true;
            } else {
                copy = (unsigned char *)malloc(len);
                memcpy(copy, s.data, len);
                keep_env = true;
            }
        } else {
            size_t op = pick(4);
            if (op == 0) {
                len = 1 + pick(s.len);
                copy = (unsigned char *)malloc(len);
                memcpy(copy, s.data, len);
            } else if (op == 1 && s.len > 2) {
                size_t max_del = s.len - 2 < 8 ? s.len - 2 : 8;
                size_t del = 1 + pick(max_del);
                size_t at = 1 + pick(s.len - 1 - del + 1);
                len = s.len - del;
                copy = (unsigned char *)malloc(len);
                memcpy(copy, s.data, at);
                memcpy(copy + at, s.data + at + del, s.len - at - del);
            } else if (op == 2) {
                size_t ins = 1 + pick(8);
                size_t at = 1 + pick(s.len);
                len = s.len + ins;
                copy = (unsigned char *)malloc(len);
                memcpy(copy, s.data, at);
                for (size_t j = 0; j < ins; j++)
                    copy[at + j] = (unsigned char)alphabet[pick(sizeof(alphabet) - 1)];
                memcpy(copy + at + ins, s.data + at, s.len - at);
            } else {
                copy = (unsigned char *)malloc(len);
                memcpy(copy, s.data, len);
            }
        }

        if (!is_pq)
            copy[0] = (unsigned char)(pick(128) * 2);        /* CSV options */
        else
            copy[0] = choose_pq_mode(s.prefer_x);            /* Parquet: usecols, max_rows, where */

        /* Keep outer PAR1 + footer length intact on most Parquet-aware rounds. */
        size_t lo = (keep_env && len > 13 && pick(16) != 0) ? 5 : 1;
        size_t hi = (keep_env && len > 13 && lo == 5) ? len - 8 : len;
        size_t fstart_now = (keep_env && len >= 13 + flen) ? len - 8 - flen : lo;

        for (size_t m = pick(8); m > 0 && hi > lo; m--) {
            size_t at = lo + pick(hi - lo);
            switch (pick(6)) {
            case 0:
                copy[at] ^= (unsigned char)(1u << pick(8));
                break;
            case 1:
                copy[at] = (unsigned char)pick(256);
                break;
            case 2:
                copy[at] = (unsigned char)alphabet[pick(sizeof(alphabet) - 1)];
                break;
            case 3:
                write_boundary_pattern(copy + at, hi - at);
                break;
            case 4:
                if (keep_env && flen > 0) {
                    size_t fat = fstart_now + pick(flen);
                    if (pick(3) == 0)
                        write_boundary_pattern(copy + fat, (len - 8) - fat);
                    else
                        copy[fat] = (unsigned char)pick(256);
                } else if (len > 9) {
                    copy[len - 9 - pick(len < 80 ? len - 9 : 64)] = (unsigned char)pick(256);
                }
                break;
            default:
                if (keep_env && fstart_now > 5) {
                    size_t dat = 5 + pick(fstart_now - 5);
                    if (pick(3) == 0)
                        write_boundary_pattern(copy + dat, fstart_now - dat);
                    else
                        copy[dat] ^= (unsigned char)(1u << pick(8));
                } else {
                    copy[at] ^= (unsigned char)(1u << pick(8));
                }
                break;
            }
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
