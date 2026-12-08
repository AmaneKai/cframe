#include "df_api.h"
#include "df_internal.h"
#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Column kinds. They are the df_csv_type values; AUTO also means "no value yet". */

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

/* The input: a memory buffer, or a file that is read one chunk at a time. */
#define DF__CSV_CHUNK 65536

typedef struct {
    FILE       *fp;
    char       *chunk;
    const char *mem;
    size_t      mem_len;
    const char *p;
    const char *end;
} df__src;

static bool df__src_fill(df__src *s)
{
    if (s->p < s->end)
        return true;
    if (!s->fp)
        return false;

    size_t got = fread(s->chunk, 1, DF__CSV_CHUNK, s->fp);
    s->p = s->chunk;
    s->end = s->chunk + got;

    return got > 0;
}

static int df__peek(df__src *s)
{
    return df__src_fill(s) ? (unsigned char)*s->p : EOF;
}

static bool df__src_rewind(df__src *s)
{
    if (s->fp) {
        if (fseek(s->fp, 0, SEEK_SET) != 0)
            return false;
        s->p = s->end = s->chunk;
    } else {
        s->p = s->mem;
        s->end = s->mem + s->mem_len;
    }
    return true;
}

static bool df__is_eol(int c)
{
    return c == '\r' || c == '\n' || c == EOF;
}

static void df__eat_eol(df__src *s)
{
    if (df__peek(s) == '\r') s->p++;
    if (df__peek(s) == '\n') s->p++;
}

/* Read one field. *why is set when the text is wrong; it stays NULL when memory runs out. */
static bool df__csv_next(df__src *s, df__csv_buf *out, const df_csv_opts *o,
                         bool *quoted, bool *eol, const char **why)
{
    if (!df__csv_reset(out))
        return false;

    int delim = (unsigned char)o->delim;
    int c = df__peek(s);
    *quoted = false;

    while (o->skip_space && c != delim && (c == ' ' || c == '\t')) {
        s->p++;
        c = df__peek(s);
    }

    if (c == '"') {
        *quoted = true;
        s->p++;
        for (;;) {
            c = df__peek(s);
            if (c == EOF) {
                *why = "a quote is never closed";
                return false;
            }
            s->p++;
            if (c == '"') {
                if (df__peek(s) != '"')
                    break;
                s->p++;
            }
            if (c == 0) {
                *why = "the input holds a NUL byte";
                return false;
            }
            if (!df__csv_putc(out, (char)c))
                return false;
        }

        for (c = df__peek(s); c != delim && (c == ' ' || c == '\t'); c = df__peek(s))
            s->p++;
        if (c != delim && !df__is_eol(c)) {
            *why = "text follows a closing quote";
            return false;
        }
    } else {
        for (; c != delim && !df__is_eol(c); c = df__peek(s)) {
            if (c == 0) {
                *why = "the input holds a NUL byte";
                return false;
            }
            if (!df__csv_putc(out, (char)c))
                return false;
            s->p++;
        }
    }

    if (df__peek(s) == delim) {
        s->p++;
        *eol = false;
    } else {
        *eol = true;
        df__eat_eol(s);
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

/* na_values replaces the default words. An empty field is always a null. */
static bool df__csv_is_null_with(const char *s, size_t len, bool quoted,
                                 const char *const *na_values)
{
    if (quoted)
        return false;
    const char *t;
    size_t n;
    df__trim_span(s, len, &t, &n);
    if (n == 0)
        return true;

    if (na_values) {
        for (; *na_values; na_values++) {
            if (strlen(*na_values) == n && memcmp(*na_values, t, n) == 0)
                return true;
        }
        return false;
    }

    return df__ci_eq(t, n, "null") || df__ci_eq(t, n, "na")
        || df__ci_eq(t, n, "n/a")  || df__ci_eq(t, n, "nan");
}

static bool df__csv_is_null(const char *s, size_t len, bool quoted)
{
    return df__csv_is_null_with(s, len, quoted, NULL);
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

/* ---------- dates and times, without time zones ---------- */

static int64_t df__days_from_civil(int64_t y, unsigned m, unsigned d)
{
    y -= m <= 2;
    int64_t era = (y >= 0 ? y : y - 399) / 400;
    unsigned yoe = (unsigned)(y - era * 400);
    unsigned doy = (153 * (m > 2 ? m - 3 : m + 9) + 2) / 5 + d - 1;
    unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;

    return era * 146097 + (int64_t)doe - 719468;
}

static bool df__digits(const char *s, size_t n, unsigned *out)
{
    unsigned v = 0;
    for (size_t i = 0; i < n; i++) {
        if (!isdigit((unsigned char)s[i]))
            return false;
        v = v * 10 + (unsigned)(s[i] - '0');
    }
    *out = v;
    return true;
}

/* "Z", "+HH:MM" or "+HHMM": the seconds to subtract to get UTC. */
static bool df__parse_zone(const char *z, size_t n, int64_t *offset)
{
    *offset = 0;
    if (n == 0 || (n == 1 && z[0] == 'Z'))
        return true;

    unsigned h, m;
    bool colon = n == 6 && z[3] == ':';
    if ((n != 5 && !colon) || (z[0] != '+' && z[0] != '-')
        || !df__digits(z + 1, 2, &h) || !df__digits(z + (colon ? 4 : 3), 2, &m)
        || h > 23 || m > 59)
        return false;

    *offset = (int64_t)(h * 3600 + m * 60) * (z[0] == '-' ? -1 : 1);
    return true;
}

/* "YYYY-MM-DD", then optionally " HH:MM" or " HH:MM:SS" (or "T" for the space).
 * A time can end in a zone. The result is then in UTC. */
static bool df__parse_time_span(const char *s, size_t len, bool drop_fraction, int64_t *out)
{
    const char *t;
    size_t n;
    df__trim_span(s, len, &t, &n);

    unsigned y, mo, d, h = 0, mi = 0, sec = 0;
    if (n < 10 || t[4] != '-' || t[7] != '-'
        || !df__digits(t, 4, &y) || !df__digits(t + 5, 2, &mo) || !df__digits(t + 8, 2, &d))
        return false;

    size_t at = 10;
    int64_t offset = 0;
    if (n > 10) {
        if (n < 16 || (t[10] != ' ' && t[10] != 'T') || t[13] != ':'
            || !df__digits(t + 11, 2, &h) || !df__digits(t + 14, 2, &mi))
            return false;
        at = 16;

        if (n >= 19 && t[16] == ':') {
            if (!df__digits(t + 17, 2, &sec))
                return false;
            at = 19;

            if (drop_fraction && at + 1 < n && t[at] == '.' && isdigit((unsigned char)t[at + 1])) {
                for (at++; at < n && isdigit((unsigned char)t[at]); at++)
                    ;
            }
        }

        if (!df__parse_zone(t + at, n - at, &offset))
            return false;
    }

    static const unsigned char month_days[] = { 31, 29, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    bool leap = y % 4 == 0 && (y % 100 != 0 || y % 400 == 0);
    if (mo < 1 || mo > 12 || d < 1 || d > month_days[mo - 1] || (mo == 2 && d == 29 && !leap)
        || h > 23 || mi > 59 || sec > 59)
        return false;

    if (out)
        *out = df__days_from_civil(y, mo, d) * 86400 + h * 3600 + mi * 60 + sec - offset;

    return true;
}

DF_API bool df_parse_time(const char *s, int64_t *out)
{
    return s && df__parse_time_span(s, strlen(s), false, out);
}

typedef struct {
    int64_t   days;
    int64_t   rest;
    long long year;
    unsigned  month;
    unsigned  day;
} df__when;

static df__when df__split(int64_t secs)
{
    df__when w;
    df__civil(secs, &w.days, &w.rest, &w.year, &w.month, &w.day);
    return w;
}

DF_API int df_year(int64_t secs)   { return (int)df__split(secs).year; }
DF_API int df_month(int64_t secs)  { return (int)df__split(secs).month; }
DF_API int df_day(int64_t secs)    { return (int)df__split(secs).day; }
DF_API int df_hour(int64_t secs)   { return (int)(df__split(secs).rest / 3600); }
DF_API int df_minute(int64_t secs) { return (int)(df__split(secs).rest / 60 % 60); }
DF_API int df_second(int64_t secs) { return (int)(df__split(secs).rest % 60); }

/* 1970-01-01 was a Thursday, which is day 3. */
DF_API int df_weekday(int64_t secs)
{
    int64_t d = (df__split(secs).days + 3) % 7;
    return (int)(d < 0 ? d + 7 : d);
}

static bool df__mark_time(void *col, uint8_t kind)
{
    if (!col || df__hdr(col)->type != df__type((int64_t)0)) {
        df__set_error("only an int64_t column can be a date");
        return false;
    }

    df__hdr(col)->time_kind = kind;
    return true;
}

DF_API bool df_mark_date(void *col)     { return df__mark_time(col, 1); }
DF_API bool df_mark_datetime(void *col) { return df__mark_time(col, 2); }

static bool df__parse_bool_span(const char *s, size_t len, bool *out)
{
    const char *t;
    size_t n;
    df__trim_span(s, len, &t, &n);

    bool yes = df__ci_eq(t, n, "true") || df__ci_eq(t, n, "1");
    if (!yes && !df__ci_eq(t, n, "false") && !df__ci_eq(t, n, "0"))
        return false;

    if (out) *out = yes;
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
    else if (h->time_kind) {
        char buf[48];
        df__format_time(buf, sizeof(buf), df__load_i64(p, h->elem_size), h->time_kind);
        fputs(buf, fp);
    }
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
        /* A lone empty name needs quotes: an empty line would be skipped. */
        const char *name = df_col_name(df->cols[c]);
        df__csv_put_str(fp, name ? name : "", df->ncols == 1 && (!name || !*name));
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

static uint8_t df__csv_promote(uint8_t cur, const char *s, size_t len)
{
    if (cur == DF_CSV_STRING)
        return cur;
    if (cur != DF_CSV_FLOAT && df__csv_parse_i64(s, len, NULL))
        return DF_CSV_INT;
    /* An integer too big for int64 stays text: a double would drop digits. */
    if (df__csv_is_digits(s, len) && !df__csv_parse_i64(s, len, NULL))
        return DF_CSV_STRING;
    if (df__csv_parse_f64(s, len, NULL))
        return DF_CSV_FLOAT;
    return DF_CSV_STRING;
}

/* What the reader knows about one column of the file. */
typedef struct {
    bool    use;
    bool    forced;
    uint8_t kind;
    void   *col;
    df__pool pool;     /* repeats in a string column share one copy */
} df__csv_col;

/* Move past the BOM, the skipped lines and the empty lines before the header. */
static bool df__csv_preamble(df__src *s, const df_csv_opts *o)
{
    if (!df__src_rewind(s)) {
        df__set_error("CSV: cannot rewind the input");
        return false;
    }

    if (df__src_fill(s) && s->end - s->p >= 2) {
        unsigned char a = (unsigned char)s->p[0], b = (unsigned char)s->p[1];
        if ((a == 0xFF && b == 0xFE) || (a == 0xFE && b == 0xFF)) {
            df__set_error("CSV: the input is UTF-16; save it as UTF-8");
            return false;
        }
        if (s->end - s->p >= 3 && a == 0xEF && b == 0xBB && (unsigned char)s->p[2] == 0xBF)
            s->p += 3;
    }

    for (size_t i = 0; i < o->skip_rows && df__peek(s) != EOF; i++) {
        while (!df__is_eol(df__peek(s)))
            s->p++;
        df__eat_eol(s);
    }

    while (df__peek(s) == '\r' || df__peek(s) == '\n')
        s->p++;

    return true;
}

static char **df__csv_read_header(df__src *s, df__csv_buf *cell, const df_csv_opts *o)
{
    char **headers = NULL;
    bool quoted = false, eol = false;
    const char *why = NULL;

    if (df__peek(s) == EOF) {
        df__set_error("CSV: the input is empty");
        return NULL;
    }

    do {
        if (!df__csv_next(s, cell, o, &quoted, &eol, &why) || !df_push(headers, cell->data)) {
            df__set_error("CSV header: %s", why ? why : "out of memory");
            df_col_free(headers);
            return NULL;
        }
    } while (!eol);

    return headers;
}

static bool df__csv_plan(df__csv_col *plan, char *const *headers, size_t ncols,
                         const df_csv_opts *o)
{
    for (size_t c = 0; c < ncols; c++)
        plan[c].use = !o->usecols;

    for (const char *const *u = o->usecols; u && *u; u++) {
        size_t found = 0;
        for (size_t c = 0; c < ncols; c++) {
            if (headers[c] && strcmp(headers[c], *u) == 0) {
                plan[c].use = true;
                found++;
            }
        }
        if (found > 1) {
            df__set_error("CSV: usecols: the header has '%s' more than once", *u);
            return false;
        }
        if (!found) {
            df__set_error("CSV: usecols: no column '%s'", *u);
            return false;
        }
    }

    for (const df_csv_col_type *t = o->types; t && t->col; t++) {
        bool found = false;
        for (size_t c = 0; c < ncols; c++) {
            if (headers[c] && strcmp(headers[c], t->col) == 0) {
                plan[c].kind = (uint8_t)t->type;
                plan[c].forced = t->type != DF_CSV_AUTO;
                found = true;
                break;
            }
        }
        if (!found) {
            df__set_error("CSV: types: no column '%s'", t->col);
            return false;
        }
    }

    return true;
}

static bool df__csv_infer_pass(df__src *s, df__csv_buf *cell, df__csv_col *plan,
                               size_t ncols, const df_csv_opts *o, size_t *out_nrows)
{
    size_t nrows = 0;
    const char *why = NULL;

    while (df__peek(s) != EOF && (!o->max_rows || nrows < o->max_rows)) {
        /* With one column, an empty line is a null row. */
        int first = df__peek(s);
        if (ncols > 1 && (first == '\r' || first == '\n')) { s->p++; continue; }

        size_t c = 0;
        bool quoted = false, eol = false;
        do {
            if (!df__csv_next(s, cell, o, &quoted, &eol, &why))
                goto fail;

            if (c >= ncols) {
                if (cell->len || quoted) {
                    why = "more fields than the header";
                    goto fail;
                }
            } else if (plan[c].use && !plan[c].forced) {
                bool as_text = quoted && !o->infer_quoted;
                if (as_text)
                    plan[c].kind = DF_CSV_STRING;
                else if (!df__csv_is_null_with(cell->data, cell->len, false, o->na_values))
                    plan[c].kind = df__csv_promote(plan[c].kind, cell->data, cell->len);
            }
            c++;
        } while (!eol);

        nrows++;
    }

    *out_nrows = nrows;
    return true;

fail:
    if (why)
        df__set_error("CSV data row %zu: %s", nrows + 1, why);
    else
        df__set_error("CSV: out of memory");

    return false;
}

static bool df__csv_alloc_col(df__csv_col *pc, const char *name, size_t nrows)
{
    if (pc->kind == DF_CSV_AUTO)
        pc->kind = DF_CSV_STRING;

    size_t esz = pc->kind == DF_CSV_STRING ? sizeof(char *)
               : pc->kind == DF_CSV_FLOAT  ? sizeof(double)
               : pc->kind == DF_CSV_BOOL   ? sizeof(bool)
               : sizeof(int64_t);

    pc->col = df__col_grow(NULL, nrows, esz);
    if (!pc->col)
        return false;

    df_col_hdr *h = df__hdr(pc->col);
    h->name = df__strdup(name ? name : "");
    if (!h->name)
        return false;

    switch (pc->kind) {
    case DF_CSV_STRING: h->type = DF_T_STR;  h->own_ptrs = true; break;
    case DF_CSV_FLOAT:  h->type = df__type((double)0); h->is_flt = true; break;
    case DF_CSV_BOOL:   h->type = DF_T_BOOL; h->is_uns = true; break;
    default:
        h->type = df__type((int64_t)0);
        h->time_kind = pc->kind == DF_CSV_DATE ? 1 : pc->kind == DF_CSV_DATETIME ? 2 : 0;
        break;
    }

    return true;
}

/* Add one field. *bad is set if the text does not fit the column type. */
static bool df__csv_push_cell(df__csv_col *pc, const char *s, size_t len, bool quoted,
                              const df_csv_opts *o, bool *bad)
{
    size_t esz = df__hdr(pc->col)->elem_size;
    /* In a string column, a quoted field is never a null. */
    bool keep_text = quoted && pc->kind == DF_CSV_STRING;

    if (df__csv_is_null_with(s, len, keep_text, o->na_values)) {
        void *next = df__col_push_null(pc->col, esz);
        if (!next) return false;
        pc->col = next;
        return true;
    }

    if (pc->kind == DF_CSV_STRING) {
        char *text = df__pool_get(&pc->pool, s);
        if (!text) return false;
        /* Make room first, so a failure leaves the column in place. */
        void *room = df__col_grow(pc->col, df_len(pc->col) + 1, esz);
        if (!room) {
            df__str_release(text);
            return false;
        }
        pc->col = room;
        pc->col = df__col_push_owned((char **)pc->col, text);
        return true;
    }

    int64_t i = 0;
    double f = 0.0;
    bool b = false;
    const void *value = &i;
    bool ok;

    if (pc->kind == DF_CSV_FLOAT) {
        ok = df__csv_parse_f64(s, len, &f);
        value = &f;
    } else if (pc->kind == DF_CSV_BOOL) {
        ok = df__parse_bool_span(s, len, &b);
        value = &b;
    } else if (pc->kind == DF_CSV_INT) {
        ok = df__csv_parse_i64(s, len, &i);
    } else {
        ok = df__parse_time_span(s, len, o->drop_fraction, &i);
        if (ok && pc->kind == DF_CSV_DATE && i % 86400 != 0)
            ok = false;
    }

    if (!ok) {
        *bad = true;
        return false;
    }

    void *next = df__col_grow(pc->col, df_len(pc->col) + 1, esz);
    if (!next) return false;
    memcpy((char *)next + df__hdr(next)->len * esz, value, esz);
    df__hdr(next)->len++;
    pc->col = next;

    return true;
}

static bool df__csv_fill_pass(df__src *s, df__csv_buf *cell, df__csv_col *plan,
                              size_t ncols, const df_csv_opts *o, size_t nrows)
{
    const char *why = NULL;

    for (size_t row = 0; row < nrows && df__peek(s) != EOF; ) {
        int first = df__peek(s);
        if (ncols > 1 && (first == '\r' || first == '\n')) { s->p++; continue; }

        size_t c = 0;
        bool quoted = false, eol = false, bad = false;
        do {
            if (!df__csv_next(s, cell, o, &quoted, &eol, &why))
                goto oom;
            if (c < ncols && plan[c].use
                && !df__csv_push_cell(&plan[c], cell->data, cell->len, quoted, o, &bad)) {
                if (!bad)
                    goto oom;
                df__set_error("CSV data row %zu, column '%s': '%.40s' does not fit the type",
                              row + 1, df_col_name(plan[c].col), cell->data);
                return false;
            }
            c++;
        } while (!eol);

        for (; c < ncols; c++) {
            if (plan[c].use && !df__csv_push_cell(&plan[c], "", 0, false, o, &bad))
                goto oom;
        }
        row++;
    }
    return true;

oom:
    df__set_error("CSV: out of memory");
    return false;
}

/* Read the input twice: first to find the types and the row count, then the values. */
static df_t *df__csv_read(df__src *s, df_csv_opts o)
{
    if (!o.delim)
        o.delim = ',';
    if (o.delim == '"' || o.delim == '\n' || o.delim == '\r') {
        df__set_error("CSV: delim cannot be a quote or a line break");
        return NULL;
    }

    df__csv_buf cell = {0};
    char **headers = NULL, **again = NULL;
    df__csv_col *plan = NULL;
    void **cols = NULL;
    df_t *df = NULL;
    size_t ncols = 0, nrows = 0, nout = 0;

    if (!df__csv_preamble(s, &o))
        goto done;
    headers = df__csv_read_header(s, &cell, &o);
    if (!headers)
        goto done;

    ncols = df_len(headers);
    plan = (df__csv_col *)DF_CALLOC(ncols, sizeof(*plan));
    cols = (void **)DF_CALLOC(ncols, sizeof(*cols));
    if (!plan || !cols) {
        df__set_error("CSV: out of memory");
        goto done;
    }

    if (!df__csv_plan(plan, headers, ncols, &o)
        || !df__csv_infer_pass(s, &cell, plan, ncols, &o, &nrows))
        goto done;

    for (size_t c = 0; c < ncols; c++) {
        if (plan[c].use && !df__csv_alloc_col(&plan[c], headers[c], nrows)) {
            df__set_error("CSV: out of memory");
            goto done;
        }
    }

    if (!df__csv_preamble(s, &o))
        goto done;
    again = df__csv_read_header(s, &cell, &o);
    if (!again || !df__csv_fill_pass(s, &cell, plan, ncols, &o, nrows))
        goto done;
    if (s->fp && ferror(s->fp)) {
        df__set_error("CSV: read error");
        goto done;
    }

    for (size_t c = 0; c < ncols; c++) {
        if (plan[c].use) {
            cols[nout++] = plan[c].col;
            plan[c].col = NULL;
        }
    }
    df = df__from_cols(cols, nout);   /* frees the columns on failure */

done:
    for (size_t c = 0; plan && c < ncols; c++) {
        df__pool_free(&plan[c].pool);
        df__col_free(plan[c].col);
    }
    DF_FREE(plan);
    DF_FREE(cols);
    df_col_free(headers);
    df_col_free(again);
    DF_FREE(cell.data);

    return df;
}

DF_API df_t *df_read_csv_mem_opts(const char *buf, size_t len, df_csv_opts opts)
{
    if (!buf || len == 0) {
        df__set_error("CSV: the input is empty");
        return NULL;
    }

    df__src s = { .mem = buf, .mem_len = len };
    return df__csv_read(&s, opts);
}

DF_API df_t *df_read_csv_opts(const char *path, df_csv_opts opts)
{
    if (!path) {
        df__set_error("CSV: no path");
        return NULL;
    }

    FILE *fp = fopen(path, "rb");
    if (!fp) {
        df__set_error("cannot open '%s': %s", path, strerror(errno));
        return NULL;
    }
    if (fseek(fp, 0, SEEK_SET) != 0) {
        df__set_error("'%s' is not a regular file; use df_read_csv_mem", path);
        fclose(fp);
        return NULL;
    }

    df_t *df = NULL;
    df__src s = { .fp = fp, .chunk = (char *)DF_MALLOC(DF__CSV_CHUNK) };
    if (s.chunk)
        df = df__csv_read(&s, opts);
    else
        df__set_error("CSV: out of memory");

    DF_FREE(s.chunk);
    fclose(fp);

    return df;
}

DF_API df_t *df_read_csv_mem(const char *buf, size_t len)
{
    return df_read_csv_mem_opts(buf, len, (df_csv_opts){0});
}

DF_API df_t *df_read_csv(const char *path)
{
    return df_read_csv_opts(path, (df_csv_opts){0});
}
