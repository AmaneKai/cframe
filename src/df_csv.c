#include "df_api.h"
#include "df_internal.h"
#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum {
    DF__CSV_EMPTY = 0,
    DF__CSV_I64   = 1,
    DF__CSV_F64   = 2,
    DF__CSV_STR   = 3
};

typedef struct {
    char  *data;
    size_t len;
    size_t cap;
} df__csv_buf;

static bool df__csv_putc(df__csv_buf *b, char ch)
{
    if (b->len + 2 > b->cap) {
        size_t next = b->cap ? b->cap * 2 : 64;
        char *p = (char *)DF_REALLOC(b->data, next);
        if (!p) return false;
        b->data = p;
        b->cap  = next;
    }
    b->data[b->len++] = ch;
    b->data[b->len]   = '\0';
    return true;
}

static bool df__csv_reset(df__csv_buf *b)
{
    b->len = 0;
    if (!b->data) {
        b->data = (char *)DF_MALLOC(64);
        if (!b->data) return false;
        b->cap = 64;
    }
    b->data[0] = '\0';
    return true;
}

/* *why is set when the text is wrong; it stays NULL when memory runs out. */
static bool df__csv_read_quoted(const char **p, const char *end, df__csv_buf *out,
                                const char **why)
{
    const char *s = *p + 1; /* skip opening quote */
    bool closed = false;
    while (s < end) {
        if (*s == '"') {
            if (s + 1 < end && s[1] == '"') {
                if (!df__csv_putc(out, '"')) return false;
                s += 2;
                continue;
            }
            s++; /* closing quote */
            closed = true;
            break;
        }
        if (!df__csv_putc(out, *s++)) return false;
    }
    if (!closed) {
        *why = "a quote is never closed";
        return false;
    }
    while (s < end && (*s == ' ' || *s == '\t'))
        s++;
    if (s < end && *s != ',' && *s != '\r' && *s != '\n') {
        *why = "text follows a closing quote";
        return false;
    }
    *p = s;
    return true;
}

static bool df__csv_next(const char **p, const char *end, df__csv_buf *out,
                         bool *quoted, bool *eol, const char **why)
{
    if (!df__csv_reset(out))
        return false;

    const char *s = *p;
    *quoted = false;

    if (s < end && *s == '"') {
        *quoted = true;
        if (!df__csv_read_quoted(&s, end, out, why))
            return false;
    } else {
        while (s < end && *s != ',' && *s != '\r' && *s != '\n') {
            if (!df__csv_putc(out, *s++))
                return false;
        }
    }

    if (s < end && *s == ',') {
        *eol = false;
        *p = s + 1;
    } else {
        *eol = true;
        if (s < end && *s == '\r') s++;
        if (s < end && *s == '\n') s++;
        *p = s;
    }
    return true;
}

static bool df__ci_eq(const char *s, size_t n, const char *lit)
{
    if (strlen(lit) != n)
        return false;
    for (size_t i = 0; i < n; i++) {
        if (tolower((unsigned char)s[i]) != lit[i])
            return false;
    }
    return true;
}

static void df__trim_span(const char *s, size_t len, const char **os, size_t *olen)
{
    size_t a = 0, b = len;
    while (a < b && (s[a] == ' ' || s[a] == '\t')) a++;
    while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t')) b--;
    *os = s + a;
    *olen = b - a;
}

static bool df__csv_is_null(const char *s, size_t len, bool quoted)
{
    if (quoted)
        return false;
    const char *t;
    size_t n;
    df__trim_span(s, len, &t, &n);
    return n == 0 || df__ci_eq(t, n, "null") || df__ci_eq(t, n, "na")
                  || df__ci_eq(t, n, "n/a")  || df__ci_eq(t, n, "nan");
}

static bool df__csv_parse_i64(const char *s, size_t len, int64_t *out)
{
    const char *t;
    size_t n;
    df__trim_span(s, len, &t, &n);
    if (n == 0) return false;

    size_t off = (t[0] == '+' || t[0] == '-') ? 1 : 0;
    if (off >= n || !isdigit((unsigned char)t[off]))
        return false;

    errno = 0;
    char *ep = NULL;
    long long v = strtoll(t, &ep, 10);
    if (errno != 0 || ep != t + n)
        return false;

    if (out) *out = (int64_t)v;
    return true;
}

static bool df__csv_parse_f64(const char *s, size_t len, double *out)
{
    const char *t;
    size_t n;
    df__trim_span(s, len, &t, &n);
    if (n == 0) return false;

    size_t off = (t[0] == '+' || t[0] == '-') ? 1 : 0;
    if (off < n && (df__ci_eq(t + off, n - off, "inf") || df__ci_eq(t + off, n - off, "infinity"))) {
        if (out) *out = strtod(t, NULL);
        return true;
    }
    if (off >= n || (!isdigit((unsigned char)t[off]) && t[off] != '.'))
        return false;
    if (off + 1 < n && t[off] == '0' && (t[off + 1] == 'x' || t[off + 1] == 'X'))
        return false;

    errno = 0;
    char *ep = NULL;
    double v = strtod(t, &ep);
    /* Reject overflow and NaN. A very small value is still a number. */
    if (ep != t + n || v != v || (v - v) != 0.0)
        return false;

    if (out) *out = v;
    return true;
}

static void df__csv_put_str(FILE *fp, const char *s, bool force_quote)
{
    if (!s) return;
    if (!force_quote && !strpbrk(s, ",\"\r\n")) {
        fputs(s, fp);
        return;
    }

    fputc('"', fp);
    for (; *s; s++) {
        if (*s == '"') fputc('"', fp);
        fputc(*s, fp);
    }
    fputc('"', fp);
}

/* A string needs quotes if the reader would see a null or a number. */
static bool df__csv_looks_typed(const char *s)
{
    size_t n = s ? strlen(s) : 0;

    return s && (df__csv_is_null(s, n, false) || df__csv_parse_i64(s, n, NULL)
                 || df__csv_parse_f64(s, n, NULL));
}

/* Write the shortest text that reads back as the same value, and as a float. */
static void df__csv_put_f64(FILE *fp, double v, bool is_f32)
{
    char buf[40];
    int digits = is_f32 ? 6 : 15, most = is_f32 ? 9 : 17;

    for (;; digits++) {
        snprintf(buf, sizeof(buf), "%.*g", digits, v);
        double back = strtod(buf, NULL);
        if (digits >= most || (is_f32 ? (float)back == (float)v : back == v))
            break;
    }

    fputs(buf, fp);
    if (!strpbrk(buf, ".eEn"))   /* "n" covers inf and nan */
        fputs(".0", fp);
}

static void df__csv_put_cell(FILE *fp, const void *col, size_t r)
{
    if (df_is_null(col, r))
        return;

    const df_col_hdr *h = df__hdr(col);
    const char *p = (const char *)col + r * h->elem_size;

    if (h->own_ptrs)
        df__csv_put_str(fp, *(const char *const *)p,
                        df__csv_looks_typed(*(const char *const *)p));
    else if (h->is_flt)
        df__csv_put_f64(fp, df__load_f64(p, h->elem_size), h->elem_size == 4);
    else if (h->is_uns && df__is_int_size(h->elem_size))
        fprintf(fp, "%llu", (unsigned long long)df__load_u64(p, h->elem_size));
    else if (df__is_int_size(h->elem_size))
        fprintf(fp, "%lld", (long long)df__load_i64(p, h->elem_size));
}

DF_API bool df_write_csv(const df_t *df, const char *path)
{
    if (!df || !path || df->ncols == 0) {
        df__set_error("df_write_csv: nothing to write");
        return false;
    }

    FILE *fp = fopen(path, "wb");
    if (!fp) {
        df__set_error("df_write_csv: cannot open '%s': %s", path, strerror(errno));
        return false;
    }

    for (size_t c = 0; c < df->ncols; c++) {
        if (c > 0) fputc(',', fp);
        df__csv_put_str(fp, df_col_name(df->cols[c]), false);
    }
    fputc('\n', fp);

    size_t nrows = df_nrows(df);
    for (size_t r = 0; r < nrows; r++) {
        for (size_t c = 0; c < df->ncols; c++) {
            if (c > 0) fputc(',', fp);
            df__csv_put_cell(fp, df->cols[c], r);
        }
        fputc('\n', fp);
    }

    bool ok = !ferror(fp);
    ok = fclose(fp) == 0 && ok;
    if (!ok)
        df__set_error("df_write_csv: cannot write '%s'", path);

    return ok;
}

static bool df__csv_is_digits(const char *s, size_t len)
{
    const char *t;
    size_t n;
    df__trim_span(s, len, &t, &n);

    size_t i = (n && (t[0] == '+' || t[0] == '-')) ? 1 : 0;
    if (i >= n)
        return false;
    while (i < n && isdigit((unsigned char)t[i]))
        i++;

    return i == n;
}

static uint8_t df__csv_promote(uint8_t cur, const char *s, size_t len, bool quoted)
{
    if (cur == DF__CSV_STR || df__csv_is_null(s, len, quoted))
        return cur;
    if (quoted)
        return DF__CSV_STR;
    if (cur <= DF__CSV_I64 && df__csv_parse_i64(s, len, NULL))
        return DF__CSV_I64;
    /* An integer too big for int64 stays text: a double would drop digits. */
    if (df__csv_is_digits(s, len) && !df__csv_parse_i64(s, len, NULL))
        return DF__CSV_STR;
    if (df__csv_parse_f64(s, len, NULL))
        return DF__CSV_F64;
    return DF__CSV_STR;
}

static char **df__csv_read_header(const char **p, const char *end, df__csv_buf *cell,
                                  const char **why)
{
    char **headers = NULL;
    bool quoted = false, eol = false;

    do {
        if (!df__csv_next(p, end, cell, &quoted, &eol, why)) {
            df_col_free(headers);
            return NULL;
        }
        if (!df_push(headers, cell->data)) {
            df_col_free(headers);
            return NULL;
        }
    } while (!eol);

    return headers;
}

static bool df__csv_infer_pass(const char *p, const char *end, df__csv_buf *cell,
                               uint8_t *kinds, size_t ncols, size_t *out_nrows,
                               const char **why)
{
    size_t nrows = 0;

    while (p < end) {
        /* With one column, an empty line is a null row. */
        if (ncols > 1 && (*p == '\r' || *p == '\n')) { p++; continue; }

        size_t c = 0;
        bool quoted = false, eol = false;
        do {
            if (!df__csv_next(&p, end, cell, &quoted, &eol, why)) {
                *out_nrows = nrows;
                return false;
            }
            if (c < ncols) {
                kinds[c] = df__csv_promote(kinds[c], cell->data, cell->len, quoted);
            } else if (cell->len || quoted) {
                *why = "more fields than the header";
                *out_nrows = nrows;
                return false;
            }
            c++;
        } while (!eol);

        nrows++;
    }

    for (size_t c = 0; c < ncols; c++) {
        if (kinds[c] == DF__CSV_EMPTY)
            kinds[c] = DF__CSV_STR;
    }

    *out_nrows = nrows;
    return true;
}

static void **df__csv_alloc_cols(char *const *headers, const uint8_t *kinds,
                                 size_t ncols, size_t nrows)
{
    void **cols = (void **)DF_CALLOC(ncols, sizeof(void *));
    if (!cols) return NULL;

    for (size_t c = 0; c < ncols; c++) {
        size_t esz = kinds[c] == DF__CSV_I64 ? sizeof(int64_t)
                   : kinds[c] == DF__CSV_F64 ? sizeof(double)
                   : sizeof(char *);

        cols[c] = df__col_grow(NULL, nrows, esz);
        if (!cols[c]) goto fail;

        df_col_hdr *h = df__hdr(cols[c]);
        h->name = df__strdup(headers[c] ? headers[c] : "");
        if (!h->name) goto fail;

        if (kinds[c] == DF__CSV_I64) {
            h->type = df__type((int64_t)0);
        } else if (kinds[c] == DF__CSV_F64) {
            h->type   = df__type((double)0);
            h->is_flt = true;
        } else {
            h->type     = DF_T_STR;
            h->own_ptrs = true;
        }
    }
    return cols;

fail:
    for (size_t i = 0; i < ncols; i++)
        df__col_free(cols[i]);
    DF_FREE(cols);
    return NULL;
}

static bool df__csv_push_cell(void **slot, uint8_t kind, const char *s, size_t len, bool quoted)
{
    size_t esz = df__hdr(*slot)->elem_size;

    if (df__csv_is_null(s, len, quoted)) {
        void *next = df__col_push_null(*slot, esz);
        if (!next) return false;
        *slot = next;
        return true;
    }

    if (kind == DF__CSV_STR) {
        char **next = df__col_push_str((char **)*slot, s);
        if (!next) return false;
        *slot = next;
        return true;
    }

    void *next = df__col_grow(*slot, df_len(*slot) + 1, esz);
    if (!next) return false;
    df_col_hdr *h = df__hdr(next);

    if (kind == DF__CSV_I64) {
        int64_t v = 0;
        df__csv_parse_i64(s, len, &v);
        ((int64_t *)next)[h->len++] = v;
    } else {
        double v = 0.0;
        df__csv_parse_f64(s, len, &v);
        ((double *)next)[h->len++] = v;
    }

    *slot = next;
    return true;
}

static bool df__csv_fill_pass(const char *p, const char *end, df__csv_buf *cell,
                              void **cols, const uint8_t *kinds, size_t ncols)
{
    const char *why = NULL;

    while (p < end) {
        if (ncols > 1 && (*p == '\r' || *p == '\n')) { p++; continue; }

        size_t c = 0;
        bool quoted = false, eol = false;
        do {
            if (!df__csv_next(&p, end, cell, &quoted, &eol, &why))
                return false;
            if (c < ncols && !df__csv_push_cell(&cols[c], kinds[c], cell->data, cell->len, quoted))
                return false;
            c++;
        } while (!eol);

        for (; c < ncols; c++) {
            if (!df__csv_push_cell(&cols[c], kinds[c], "", 0, false))
                return false;
        }
    }
    return true;
}

DF_API df_t *df_read_csv_mem(const char *buf, size_t len)
{
    if (!buf || len == 0) {
        df__set_error("CSV: the input is empty");
        return NULL;
    }

    const char *p   = buf;
    const char *end = buf + len;

    /* Skip UTF-8 BOM if present */
    if (len >= 3 && (unsigned char)p[0] == 0xEF &&
        (unsigned char)p[1] == 0xBB && (unsigned char)p[2] == 0xBF)
        p += 3;

    while (p < end && (*p == '\r' || *p == '\n'))
        p++;
    if (p >= end)
        return NULL;

    df__csv_buf cell = {0};
    const char *why = NULL;
    char **headers = df__csv_read_header(&p, end, &cell, &why);
    size_t ncols = df_len(headers);
    if (!headers || ncols == 0) {
        df__set_error("CSV header: %s", why ? why : "out of memory");
        df_col_free(headers);
        DF_FREE(cell.data);
        return NULL;
    }

    const char *data_start = p;
    uint8_t *kinds = (uint8_t *)DF_CALLOC(ncols, 1);
    size_t nrows = 0;

    if (!kinds || !df__csv_infer_pass(data_start, end, &cell, kinds, ncols, &nrows, &why)) {
        if (why)
            df__set_error("CSV data row %zu: %s", nrows + 1, why);
        else
            df__set_error("CSV: out of memory");
        df_col_free(headers);
        DF_FREE(kinds);
        DF_FREE(cell.data);
        return NULL;
    }

    void **cols = df__csv_alloc_cols(headers, kinds, ncols, nrows);
    df_col_free(headers);
    if (!cols) {
        DF_FREE(kinds);
        DF_FREE(cell.data);
        return NULL;
    }

    if (!df__csv_fill_pass(data_start, end, &cell, cols, kinds, ncols)) {
        for (size_t c = 0; c < ncols; c++)
            df__col_free(cols[c]);
        DF_FREE(cols);
        DF_FREE(kinds);
        DF_FREE(cell.data);
        return NULL;
    }

    df_t *df = df__from_cols(cols, ncols);
    DF_FREE(cols);
    DF_FREE(kinds);
    DF_FREE(cell.data);
    return df;
}

DF_API df_t *df_read_csv(const char *path)
{
    if (!path)
        return NULL;

    FILE *fp = fopen(path, "rb");
    if (!fp) {
        df__set_error("cannot open '%s': %s", path, strerror(errno));
        return NULL;
    }

    char *buf = NULL;
    size_t len = 0, cap = 0;
    char chunk[4096];

    for (;;) {
        size_t got = fread(chunk, 1, sizeof(chunk), fp);
        if (got == 0) break;

        if (len + got > cap) {
            size_t next = cap ? cap * 2 : 4096;
            while (next < len + got) next *= 2;
            char *p = (char *)DF_REALLOC(buf, next);
            if (!p) { DF_FREE(buf); fclose(fp); return NULL; }
            buf = p;
            cap = next;
        }
        memcpy(buf + len, chunk, got);
        len += got;
    }

    bool err = ferror(fp) != 0;
    fclose(fp);
    if (err || !buf) {
        DF_FREE(buf);
        return NULL;
    }

    df_t *df = df_read_csv_mem(buf, len);
    DF_FREE(buf);
    return df;
}
