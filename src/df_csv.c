#include "df_api.h"
#include "df_internal.h"
#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Column kinds. They are the df_csv_type values; AUTO also means "no value yet". */

enum {
    DF__CSV_BUF_INIT   = 64,
    DF__CSV_SMALL_COPY = 16,
    DF__CSV_LINE_BLOCK = 255,
    DF__CSV_OUT_BUF    = 65536,
    DF__CSV_BOOL_WORDS = 100,     /* an internal column kind: only true and false are bool */
};

typedef struct {
    char  *data;
    size_t len;
    size_t cap;
} df__csv_buf;

static bool df__csv_putc(df__csv_buf *b, char ch)
{
    if (b->len > SIZE_MAX - 2)
        return false;
    size_t need = b->len + 2;
    if (need > b->cap) {
        size_t next = df__grow_cap(b->cap, need, DF__CSV_BUF_INIT);
        char *p = (char *)DF_REALLOC(b->data, next);
        if (!p) return false;
        b->data = p;
        b->cap  = next;
    }
    b->data[b->len++] = ch;
    b->data[b->len]   = '\0';
    return true;
}

static bool df__csv_append(df__csv_buf *b, const char *s, size_t n)
{
    if (n > SIZE_MAX - 1 || b->len > SIZE_MAX - 1 - n)
        return false;
    size_t need = b->len + n + 1;
    if (need > b->cap) {
        size_t next = df__grow_cap(b->cap, need, DF__CSV_BUF_INIT);
        char *p = (char *)DF_REALLOC(b->data, next);
        if (!p) return false;
        b->data = p;
        b->cap  = next;
    }
    if (n <= DF__CSV_SMALL_COPY) {
        for (size_t i = 0; i < n; i++)
            b->data[b->len + i] = s[i];
    } else {
        memcpy(b->data + b->len, s, n);
    }
    b->len += n;
    b->data[b->len] = '\0';
    return true;
}

static bool df__csv_reset(df__csv_buf *b)
{
    b->len = 0;
    if (!b->data) {
        b->data = (char *)DF_MALLOC(DF__CSV_BUF_INIT);
        if (!b->data) return false;
        b->cap = DF__CSV_BUF_INIT;
    }
    b->data[0] = '\0';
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

static bool df__csv_read_quoted(df__src *s, df__csv_buf *out, char delim, bool keep,
                                const char **why)
{
    s->p++;
    for (;;) {
        if (!df__src_fill(s)) {
            *why = "a quote is never closed";
            return false;
        }

        /* Copy the whole run up to the next quote at once. */
        const char *a = s->p, *e = s->end, *q = a;
        while (q < e && *q != '"' && *q != '\0')
            q++;
        if (keep && q > a && !df__csv_append(out, a, (size_t)(q - a)))
            return false;
        s->p = q;
        if (q == e)
            continue;
        if (*q == '\0') {
            *why = "the input holds a NUL byte";
            return false;
        }

        s->p++;
        if (df__peek(s) != '"')
            break;
        s->p++;
        if (keep && !df__csv_putc(out, '"'))
            return false;
    }

    int c = df__peek(s);
    while (c != (unsigned char)delim && (c == ' ' || c == '\t')) {
        s->p++;
        c = df__peek(s);
    }
    if (c != (unsigned char)delim && !df__is_eol(c)) {
        *why = "text follows a closing quote";
        return false;
    }
    return true;
}

/* The first byte in [q, e) that is delim, a line break or a NUL byte, or e. It tests eight
 * bytes at a time for delim or any byte below 14, which covers \n, \r and NUL. A word
 * with such a byte is then searched byte by byte. */
static const char *df__csv_scan(const char *q, const char *e, char delim)
{
    const uint64_t lo = 0x0101010101010101ULL, hi = 0x8080808080808080ULL;
    uint64_t d = lo * (unsigned char)delim;

    while (q + 8 <= e) {
        uint64_t w;
        memcpy(&w, q, 8);
        uint64_t a = w ^ d;
        if ((((a - lo) & ~a) | ((w - 14 * lo) & ~w)) & hi)
            break;
        q += 8;
    }
    while (q < e && *q != delim && *q != '\n' && *q != '\r' && *q != '\0')
        q++;
    return q;
}

static bool df__csv_read_unquoted(df__src *s, df__csv_buf *out, char delim, bool keep,
                                  const char **why)
{
    while (df__src_fill(s)) {
        const char *a = s->p, *e = s->end, *q = df__csv_scan(a, e, delim);
        if (keep && q > a && !df__csv_append(out, a, (size_t)(q - a)))
            return false;
        s->p = q;
        if (q < e)
            break;
    }
    if (df__peek(s) == 0) {
        *why = "the input holds a NUL byte";
        return false;
    }
    return true;
}

/* Read one field. *why is set when the text is wrong; it stays NULL when memory runs out.
 * With keep false the field is only skipped, and out stays empty. */
static bool df__csv_next(df__src *s, df__csv_buf *out, const df_csv_opts *o, bool keep,
                         bool *quoted, bool *eol, const char **why)
{
    if (!df__csv_reset(out))
        return false;

    char delim = o->delim;
    int c = df__peek(s);
    *quoted = false;

    while (o->skip_space && c != (unsigned char)delim && (c == ' ' || c == '\t')) {
        s->p++;
        c = df__peek(s);
    }

    if (c == '"') {
        *quoted = true;
        if (!df__csv_read_quoted(s, out, delim, keep, why))
            return false;
    } else if (!df__csv_read_unquoted(s, out, delim, keep, why)) {
        return false;
    }

    if (df__peek(s) == (unsigned char)delim) {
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

    if (!na_values && ((t[0] != 'n' && t[0] != 'N') || n > 4))
        return false;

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

    bool neg = t[0] == '-';
    size_t i = (t[0] == '+' || t[0] == '-') ? 1 : 0;
    if (i >= n)
        return false;

    uint64_t v = 0;
    for (; i < n; i++) {
        unsigned d = (unsigned)(unsigned char)t[i] - '0';
        if (d > 9 || v > (UINT64_MAX - d) / 10)
            return false;
        v = v * 10 + d;
    }

    uint64_t limit = neg ? (uint64_t)INT64_MAX + 1 : (uint64_t)INT64_MAX;
    if (v > limit)
        return false;

    if (out) *out = neg ? (int64_t)(0 - v) : (int64_t)v;
    return true;
}

static const double df__pow10[] = {
    1e0, 1e1, 1e2, 1e3, 1e4, 1e5, 1e6, 1e7, 1e8, 1e9, 1e10, 1e11,
    1e12, 1e13, 1e14, 1e15, 1e16, 1e17, 1e18, 1e19, 1e20, 1e21, 1e22
};

static bool df__fast_f64_exp(const char *t, size_t n, size_t *pos, int *exp_out)
{
    size_t i = *pos;
    if (i >= n || (t[i] != 'e' && t[i] != 'E'))
        return true;

    bool eneg = false;
    if (++i < n && (t[i] == '+' || t[i] == '-'))
        eneg = t[i++] == '-';
    if (i >= n)
        return false;

    int exp = 0;
    for (; i < n; i++) {
        unsigned d = (unsigned)(unsigned char)t[i] - '0';
        if (d > 9)
            return false;
        exp = exp * 10 + (int)d;
        if (exp >= 100000)
            return false;
    }
    *pos = i;
    *exp_out = eneg ? -exp : exp;
    return true;
}

/* The common case without strtod: at most 19 digits that fit in 2^53, and a
 * small power of ten. One rounded multiply or divide of two exact values is
 * the correctly rounded result. False means "use the slow path". */
static bool df__fast_f64(const char *t, size_t n, double *out)
{
    size_t i = 0;
    bool neg = false;
    if (t[0] == '+' || t[0] == '-') {
        neg = t[0] == '-';
        i = 1;
    }

    uint64_t m = 0;
    int sig = 0, frac = 0;
    bool any = false, dot = false;
    for (; i < n; i++) {
        if (t[i] == '.' && !dot) {
            dot = true;
            continue;
        }
        unsigned d = (unsigned)(unsigned char)t[i] - '0';
        if (d > 9)
            break;
        any = true;
        if (m || d) {
            if (++sig > 19)
                return false;
            m = m * 10 + d;
        }
        if (dot && ++frac >= 100000)
            return false;
    }
    if (!any)
        return false;

    int exp = 0;
    if (!df__fast_f64_exp(t, n, &i, &exp) || i != n || m > (1ULL << 53))
        return false;

    int e10 = exp - frac;
    if (e10 > 22 || e10 < -22)
        return false;

    double v = (double)m;
    v = e10 >= 0 ? v * df__pow10[e10] : v / df__pow10[-e10];
    *out = neg ? -v : v;
    return true;
}

static bool df__csv_parse_f64(const char *s, size_t len, double *out)
{
    const char *t;
    size_t n;
    df__trim_span(s, len, &t, &n);
    if (n == 0) return false;

    double fast;
    if (df__fast_f64(t, n, &fast)) {
        if (out) *out = fast;
        return true;
    }

    size_t off = (t[0] == '+' || t[0] == '-') ? 1 : 0;
    bool is_inf = off < n
               && (df__ci_eq(t + off, n - off, "inf")
                   || df__ci_eq(t + off, n - off, "infinity"));
    if (is_inf) {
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

static bool df__parse_frac_micro(const char *t, size_t n, size_t *pos,
                                 bool drop_fraction, unsigned *micro_out)
{
    size_t at = *pos;
    if (at >= n || t[at] != '.')
        return true;

    unsigned micro = 0;
    size_t digits = 0;
    for (at++; at < n && isdigit((unsigned char)t[at]); at++, digits++) {
        if (digits < 6)
            micro = micro * 10 + (unsigned)(t[at] - '0');
    }
    if (digits == 0 || (digits > 6 && !drop_fraction))
        return false;
    for (size_t k = digits; k < 6; k++)
        micro *= 10;

    *pos = at;
    *micro_out = micro;
    return true;
}

static bool df__parse_time_of_day(const char *t, size_t n, bool drop_fraction,
                                  unsigned *h, unsigned *mi, unsigned *sec,
                                  unsigned *micro, int64_t *offset)
{
    if (n < 16 || (t[10] != ' ' && t[10] != 'T') || t[13] != ':'
        || !df__digits(t + 11, 2, h) || !df__digits(t + 14, 2, mi))
        return false;

    size_t at = 16;
    if (n >= 19 && t[16] == ':') {
        if (!df__digits(t + 17, 2, sec))
            return false;
        at = 19;
        if (!df__parse_frac_micro(t, n, &at, drop_fraction, micro))
            return false;
    }

    return df__parse_zone(t + at, n - at, offset);
}

/* "YYYY-MM-DD", then optionally " HH:MM" or " HH:MM:SS[.ffffff]" (or "T" for the
 * space). A time can end in a zone. The result is microseconds since 1970, in
 * UTC. More than 6 decimals are an error, unless drop_fraction is set. */
static bool df__parse_time_span(const char *s, size_t len, bool drop_fraction, int64_t *out)
{
    const char *t;
    size_t n;
    df__trim_span(s, len, &t, &n);

    unsigned y, mo, d, h = 0, mi = 0, sec = 0, micro = 0;
    if (n < 10 || t[4] != '-' || t[7] != '-'
        || !df__digits(t, 4, &y) || !df__digits(t + 5, 2, &mo) || !df__digits(t + 8, 2, &d))
        return false;

    int64_t offset = 0;
    if (n > 10 && !df__parse_time_of_day(t, n, drop_fraction, &h, &mi, &sec, &micro, &offset))
        return false;

    static const unsigned char month_days[] = { 31, 29, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    bool leap = y % 4 == 0 && (y % 100 != 0 || y % 400 == 0);
    if (mo < 1 || mo > 12 || d < 1 || d > month_days[mo - 1] || (mo == 2 && d == 29 && !leap)
        || h > 23 || mi > 59 || sec > 59)
        return false;

    if (out)
        *out = (df__days_from_civil(y, mo, d) * 86400 + h * 3600 + mi * 60 + sec - offset)
             * 1000000 + micro;

    return true;
}

/* A date takes whole days: "2021-03-04" or "2021-03-04 00:00:00". */
static bool df__time_to_days(int64_t us, int32_t *days)
{
    int64_t d = df__floor_div(us, DF__US_DAY);
    if (us - d * DF__US_DAY != 0 || d < INT32_MIN || d > INT32_MAX)
        return false;
    *days = (int32_t)d;
    return true;
}

DF_API bool df_parse_date(const char *s, df_date *out)
{
    int64_t us;
    int32_t days;
    if (!s || !df__parse_time_span(s, strlen(s), false, &us) || !df__time_to_days(us, &days))
        return false;
    if (out)
        out->days = days;
    return true;
}

DF_API bool df_parse_datetime(const char *s, df_datetime *out)
{
    int64_t us;
    if (!s || !df__parse_time_span(s, strlen(s), false, &us))
        return false;
    if (out)
        out->us = us;
    return true;
}

DF_API df_date df_date_ymd(int year, int month, int day)
{
    return (df_date){ (int32_t)df__days_from_civil(year, (unsigned)month, (unsigned)day) };
}

DF_API df_datetime df_datetime_ymd_hms(int year, int month, int day, int hour, int minute,
                                       int second)
{
    int64_t secs = df__days_from_civil(year, (unsigned)month, (unsigned)day) * 86400
                 + (int64_t)hour * 3600 + (int64_t)minute * 60 + second;
    return (df_datetime){ secs * 1000000 };
}

DF_API df_date df_date_from_unix(int64_t secs)
{
    return (df_date){ (int32_t)df__floor_div(secs, 86400) };
}

DF_API int64_t df_date_unix(df_date d)
{
    return (int64_t)d.days * 86400;
}

/* Multiply as unsigned, so that a huge value wraps instead of being undefined. */
DF_API df_datetime df_datetime_from_unix(int64_t secs)
{
    return (df_datetime){ (int64_t)((uint64_t)secs * 1000000u) };
}

DF_API int64_t df_datetime_unix(df_datetime t)
{
    return df__floor_div(t.us, 1000000);
}

/* The calendar date and the time of day of a date or a datetime. */
typedef struct {
    int64_t   days;
    int64_t   rest;      /* microseconds since midnight */
    long long year;
    unsigned  month;
    unsigned  day;
} df__when;

static df__when df__split_days(int64_t days, int64_t rest)
{
    df__when w = { days, rest, 0, 0, 0 };
    df__civil_days(days, &w.year, &w.month, &w.day);
    return w;
}

static df__when df__split_date(df_date d)
{
    return df__split_days(d.days, 0);
}

static df__when df__split_time(df_datetime t)
{
    int64_t days = df__floor_div(t.us, DF__US_DAY);
    return df__split_days(days, t.us - days * DF__US_DAY);
}

/* 1970-01-01 was a Thursday, which is day 3. */
static int df__weekday_of(int64_t days)
{
    int64_t d = (days + 3) % 7;
    return (int)(d < 0 ? d + 7 : d);
}

DF_API int df__date_year(df_date d)      { return (int)df__split_date(d).year; }
DF_API int df__date_month(df_date d)     { return (int)df__split_date(d).month; }
DF_API int df__date_day(df_date d)       { return (int)df__split_date(d).day; }
DF_API int df__date_weekday(df_date d)   { return df__weekday_of(d.days); }
DF_API int df__time_year(df_datetime t)  { return (int)df__split_time(t).year; }
DF_API int df__time_month(df_datetime t) { return (int)df__split_time(t).month; }
DF_API int df__time_day(df_datetime t)   { return (int)df__split_time(t).day; }
DF_API int df__time_weekday(df_datetime t) { return df__weekday_of(df__split_time(t).days); }
DF_API int df__time_hour(df_datetime t)   { return (int)(df__split_time(t).rest / 3600000000LL); }
DF_API int df__time_minute(df_datetime t)
{
    return (int)(df__split_time(t).rest / 60000000LL % 60);
}
DF_API int df__time_second(df_datetime t) { return (int)(df__split_time(t).rest / 1000000 % 60); }
DF_API int df__time_micro(df_datetime t)  { return (int)(df__split_time(t).rest % 1000000); }

/* true or false, in any case, with spaces around them allowed. With digits, 1 and 0 too. */
static bool df__parse_bool_span(const char *s, size_t len, bool digits, bool *out)
{
    const char *t;
    size_t n;
    df__trim_span(s, len, &t, &n);

    bool yes = df__ci_eq(t, n, "true") || (digits && df__ci_eq(t, n, "1"));
    if (!yes && !df__ci_eq(t, n, "false") && !(digits && df__ci_eq(t, n, "0")))
        return false;

    if (out) *out = yes;
    return true;
}

/* A large output buffer: one fwrite per 64 KiB instead of one call per character. */
typedef struct {
    FILE  *fp;
    size_t n;
    df_write_opts o;
    char   sep;             /* the thousands separator of the current column */
    bool   quote_num;       /* delim can appear in a formatted number */
    char   buf[DF__CSV_OUT_BUF];
} df__out;

static void df__out_flush(df__out *w)
{
    if (w->n)
        fwrite(w->buf, 1, w->n, w->fp);
    w->n = 0;
}

static void df__out_mem(df__out *w, const char *s, size_t n)
{
    if (w->n + n > sizeof(w->buf)) {
        df__out_flush(w);
        if (n > sizeof(w->buf)) {
            fwrite(s, 1, n, w->fp);
            return;
        }
    }
    memcpy(w->buf + w->n, s, n);
    w->n += n;
}

static void df__out_c(df__out *w, char c)
{
    if (w->n == sizeof(w->buf))
        df__out_flush(w);
    w->buf[w->n++] = c;
}

static bool df__delim_in_num(char d)
{
    return (d >= '0' && d <= '9') || (d >= 'a' && d <= 'z') || (d >= 'A' && d <= 'Z')
        || d == '-' || d == '+' || d == '.' || d == '(' || d == ')';
}

static void df__out_num(df__out *w, const char *s, size_t n)
{
    if (w->quote_num && memchr(s, (unsigned char)w->o.delim, n)) {
        df__out_c(w, '"');
        df__out_mem(w, s, n);
        df__out_c(w, '"');
        return;
    }
    df__out_mem(w, s, n);
}

static void df__out_u64(df__out *w, uint64_t v, bool neg)
{
    char tmp[24];
    size_t i = sizeof(tmp);
    do {
        tmp[--i] = (char)('0' + v % 10);
        v /= 10;
    } while (v);
    if (neg)
        tmp[--i] = '-';
    df__out_num(w, tmp + i, sizeof(tmp) - i);
}

static void df__out_i64(df__out *w, int64_t v)
{
    df__out_u64(w, v < 0 ? 0 - (uint64_t)v : (uint64_t)v, v < 0);
}

static void df__csv_put_str(df__out *w, const char *s, bool force_quote)
{
    if (!s) return;
    if (!force_quote && !strchr(s, w->o.delim) && !strpbrk(s, "\"\r\n")) {
        df__out_mem(w, s, strlen(s));
        return;
    }

    df__out_c(w, '"');
    for (const char *q; (q = strchr(s, '"')); s = q + 1) {
        df__out_mem(w, s, (size_t)(q - s) + 1);
        df__out_c(w, '"');
    }
    df__out_mem(w, s, strlen(s));
    df__out_c(w, '"');
}

/* A string needs quotes if the reader would see a null, a number or a bool. */
static bool df__csv_looks_typed(const char *s)
{
    size_t n = s ? strlen(s) : 0;

    return s && (df__csv_is_null(s, n, false) || df__csv_parse_i64(s, n, NULL)
                 || df__csv_parse_f64(s, n, NULL) || df__parse_bool_span(s, n, false, NULL));
}

/* Write the text that reads back as the same value, and as a float.
 * Fast path: the fewest decimals d with round(v * 10^d) / 10^d == v, when the
 * scaled value fits in 2^53. The reader then gets exactly v back. */
static void df__csv_put_f64(df__out *w, double v, bool is_f32)
{
    uint64_t bits;
    memcpy(&bits, &v, sizeof(bits));
    bool neg = bits >> 63;
    double mag = neg ? -v : v;

    for (int d = 0; mag < 1e15 && d <= 15; d++) {
        double x = mag * df__pow10[d];
        if (x >= 9007199254740992.0)
            break;
        uint64_t m = (uint64_t)(x + 0.5);
        double back = (double)m / df__pow10[d];
        if (is_f32 ? (float)back != (float)mag : back != mag)
            continue;

        char tmp[48];
        size_t i = sizeof(tmp);
        int places = d ? d : 1;          /* "3" is written "3.0" */
        for (int k = 0; k < places; k++) {
            tmp[--i] = d ? (char)('0' + m % 10) : '0';
            if (d) m /= 10;
        }
        tmp[--i] = '.';
        do {
            tmp[--i] = (char)('0' + m % 10);
            m /= 10;
        } while (m);
        if (neg)
            tmp[--i] = '-';
        df__out_num(w, tmp + i, sizeof(tmp) - i);
        return;
    }

    char buf[48];
    int digits = is_f32 ? 6 : 15, most = is_f32 ? 9 : 17;
    for (;; digits++) {
        snprintf(buf, sizeof(buf), "%.*g", digits, v);
        double back = strtod(buf, NULL);
        if (digits >= most || (is_f32 ? (float)back == (float)v : back == v))
            break;
    }

    size_t len = strlen(buf);
    if (!strpbrk(buf, ".eEn") && len + 2 < sizeof(buf)) {   /* "n" covers inf and nan */
        buf[len++] = '.';
        buf[len++] = '0';
        buf[len] = '\0';
    }
    df__out_num(w, buf, len);
}

static void df__csv_put_grouped_num(df__out *w, const df_col_hdr *h, const char *p)
{
    char buf[96];
    if (h->is_flt && !w->o.float_decimals) {
        double v = df__load_f64(p, h->elem_size);
        /* The exact digits, then grouped. */
        for (int d = 15; d <= 17; d++) {
            snprintf(buf, sizeof(buf), "%.*g", d, v);
            if (strtod(buf, NULL) == v)
                break;
        }
        df__group_digits(buf, sizeof(buf), w->sep);
    } else if (h->is_flt) {
        double v = df__load_f64(p, h->elem_size);
        df__format_fixed(buf, sizeof(buf), v, w->o.float_decimals, w->sep);
    } else if (h->is_uns) {
        uint64_t u = df__load_u64(p, h->elem_size);
        snprintf(buf, sizeof(buf), "%llu", (unsigned long long)u);
        df__group_digits(buf, sizeof(buf), w->sep);
    } else {
        int64_t v = df__load_i64(p, h->elem_size);
        snprintf(buf, sizeof(buf), "%lld", (long long)v);
        df__group_digits(buf, sizeof(buf), w->sep);
    }
    df__csv_put_str(w, buf, false);      /* quoted if it holds the delimiter */
}

static void df__csv_put_cell(df__out *w, const void *col, size_t r)
{
    if (df_is_null(col, r))
        return;

    const df_col_hdr *h = df__hdr(col);
    const char *p = (const char *)col + r * h->elem_size;

    if (h->own_ptrs) {
        const char *s = *(const char *const *)p;
        bool quote = w->o.quote == DF_QUOTE_ALL
                  || (w->o.quote == DF_QUOTE_TYPED && df__csv_looks_typed(s));
        df__csv_put_str(w, s, quote);
    } else if (h->time_kind) {
        char buf[48];
        df__format_time(buf, sizeof(buf), df__load_i64(p, h->elem_size), h->time_kind);
        df__csv_put_str(w, buf, false);
    } else if (h->is_flt && !w->o.float_decimals && !w->sep) {
        df__csv_put_f64(w, df__load_f64(p, h->elem_size), h->elem_size == 4);
    } else if (h->type != DF_T_BOOL && (h->is_flt || (w->sep && df__is_int_size(h->elem_size)))) {
        df__csv_put_grouped_num(w, h, p);
    } else if (h->type == DF_T_BOOL) {
        df__csv_put_str(w, df__load_u64(p, h->elem_size) ? "true" : "false", false);
    } else if (h->is_uns && df__is_int_size(h->elem_size)) {
        df__out_u64(w, df__load_u64(p, h->elem_size), false);
    } else if (df__is_int_size(h->elem_size)) {
        df__out_i64(w, df__load_i64(p, h->elem_size));
    }
}

DF_API bool df_write_csv(const df_t *df, const char *path)
{
    return df__write_csv_opts(df, path, (df_write_opts){0});
}

DF_API bool df__write_csv_opts(const df_t *df, const char *path, df_write_opts opts)
{
    if (!opts.delim)
        opts.delim = ',';
    if (opts.delim == '"' || opts.delim == '\n' || opts.delim == '\r'
        || opts.thousands_sep == '"' || opts.thousands_sep == '\n' || opts.thousands_sep == '\r') {
        df__set_error("df_write_csv: the delimiter or separator cannot be a quote or a line break");
        return false;
    }
    if (!df || !path || df->ncols == 0) {
        df__set_error("df_write_csv: nothing to write");
        return false;
    }

    for (const char *const *g = opts.group_cols; g && *g; g++) {
        size_t c = 0;
        for (; c < df->ncols; c++) {
            const char *name = df_col_name(df->cols[c]);
            if (name && strcmp(name, *g) == 0)
                break;
        }
        if (c == df->ncols) {
            df__set_error("df_write_csv: no column '%s' to group", *g);
            return false;
        }
    }

    df__out *w = (df__out *)DF_MALLOC(sizeof(df__out));
    bool *grouped = (bool *)DF_MALLOC(df->ncols * sizeof(bool));
    if (!w || !grouped) {
        DF_FREE(w);
        DF_FREE(grouped);
        df__set_error("df_write_csv: out of memory");
        return false;
    }
    for (size_t c = 0; c < df->ncols; c++)
        grouped[c] = opts.thousands_sep && df__groups_digits(df->cols[c], opts.group_cols);

    w->n = 0;
    w->o = opts;
    w->quote_num = df__delim_in_num(opts.delim);
    w->fp = fopen(path, "wb");
    if (!w->fp) {
        df__set_error("df_write_csv: cannot open '%s': %s", path, strerror(errno));
        DF_FREE(w);
        DF_FREE(grouped);
        return false;
    }

    for (size_t c = 0; c < df->ncols; c++) {
        if (c > 0) df__out_c(w, opts.delim);
        /* A lone empty name needs quotes: an empty line would be skipped. */
        const char *name = df_col_name(df->cols[c]);
        df__csv_put_str(w, name ? name : "", df->ncols == 1 && (!name || !*name));
    }
    df__out_c(w, '\n');

    size_t nrows = df_nrows(df);
    for (size_t r = 0; r < nrows; r++) {
        for (size_t c = 0; c < df->ncols; c++) {
            if (c > 0) df__out_c(w, opts.delim);
            w->sep = grouped[c] ? opts.thousands_sep : 0;
            df__csv_put_cell(w, df->cols[c], r);
        }
        df__out_c(w, '\n');
    }

    df__out_flush(w);
    bool ok = !ferror(w->fp);
    ok = fclose(w->fp) == 0 && ok;
    DF_FREE(w);
    DF_FREE(grouped);
    if (!ok)
        df__set_error("df_write_csv: cannot write '%s'", path);

    return ok;
}

static uint8_t df__csv_promote(uint8_t cur, const char *s, size_t len)
{
    if (cur == DF_CSV_STRING)
        return cur;

    /* true and false only: a column of them is bool. Any other word, also 1 or 0,
     * makes the column text, and so does a true or false in a column of numbers. */
    bool word = df__parse_bool_span(s, len, false, NULL);
    if (cur == DF__CSV_BOOL_WORDS)
        return word ? cur : DF_CSV_STRING;
    if (word)
        return cur == DF_CSV_AUTO ? DF__CSV_BOOL_WORDS : DF_CSV_STRING;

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
    bool    redo;      /* numbers turned into text: read the column again */
    bool    neg_zero;  /* an integer "-0": a double keeps its sign, so convert by reading again */
    uint8_t redo_kind; /* the type for the second read */
    bool    quoted_null; /* a quoted "" was counted as a null before the type was known */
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
        if (!df__csv_next(s, cell, o, true, &quoted, &eol, &why) || !df_push(headers, cell->data)) {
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

static bool df__csv_alloc_col(df__csv_col *pc, const char *name, size_t nrows)
{
    if (pc->kind == DF_CSV_AUTO)
        pc->kind = DF_CSV_STRING;

    size_t esz = pc->kind == DF_CSV_STRING  ? sizeof(char *)
               : pc->kind == DF_CSV_FLOAT   ? sizeof(double)
               : pc->kind == DF_CSV_BOOL || pc->kind == DF__CSV_BOOL_WORDS ? sizeof(bool)
               : pc->kind == DF_CSV_INT8    ? sizeof(int8_t)
               : pc->kind == DF_CSV_INT16   ? sizeof(int16_t)
               : pc->kind == DF_CSV_INT32   ? sizeof(int32_t)
               : pc->kind == DF_CSV_DATE    ? sizeof(int32_t)
               : pc->kind == DF_CSV_FLOAT32 ? sizeof(float)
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
    case DF_CSV_BOOL:
    case DF__CSV_BOOL_WORDS: h->type = DF_T_BOOL; h->is_uns = true; break;
    case DF_CSV_INT8:    h->type = df__type((int8_t)0);  break;
    case DF_CSV_INT16:   h->type = df__type((int16_t)0); break;
    case DF_CSV_INT32:   h->type = df__type((int32_t)0); break;
    case DF_CSV_FLOAT32: h->type = DF_T_FLOAT; h->is_flt = true; break;
    case DF_CSV_DATE:     h->type = DF_T_DATE;     h->time_kind = 1; break;
    case DF_CSV_DATETIME: h->type = DF_T_DATETIME; h->time_kind = 2; break;
    default:
        h->type = df__type((int64_t)0);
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
        /* Make room first, so a failure leaves the column in place. */
        if (df_len(pc->col) == df_cap(pc->col)) {
            void *room = df__col_grow(pc->col, df_len(pc->col) + 1, esz);
            if (!room) return false;
            pc->col = room;
        }
        char *text = df__pool_get(&pc->pool, s);
        if (!text) return false;
        ((char **)pc->col)[df__hdr(pc->col)->len++] = text;
        return true;
    }

    int64_t i = 0;
    double f = 0.0;
    bool b = false;
    union { int8_t i8; int16_t i16; int32_t i32; float f32; } narrow = {0};
    const void *value = &i;
    bool ok;

    if (pc->kind == DF_CSV_FLOAT) {
        ok = df__csv_parse_f64(s, len, &f);
        value = &f;
    } else if (pc->kind == DF_CSV_BOOL || pc->kind == DF__CSV_BOOL_WORDS) {
        ok = df__parse_bool_span(s, len, pc->kind == DF_CSV_BOOL, &b);
        value = &b;
    } else if (pc->kind == DF_CSV_FLOAT32) {
        ok = df__csv_parse_f64(s, len, &f);
        narrow.f32 = (float)f;
        /* A finite number too large for float would turn into infinity. */
        if (ok && f - f == 0 && narrow.f32 - narrow.f32 != 0)
            ok = false;
        value = &narrow.f32;
    } else if (pc->kind >= DF_CSV_INT8 && pc->kind <= DF_CSV_INT32) {
        ok = df__csv_parse_i64(s, len, &i);
        int64_t max = pc->kind == DF_CSV_INT8 ? INT8_MAX
                    : pc->kind == DF_CSV_INT16 ? INT16_MAX : INT32_MAX;
        ok = ok && i <= max && i >= -max - 1;
        if (pc->kind == DF_CSV_INT8)       { narrow.i8 = (int8_t)i;   value = &narrow.i8; }
        else if (pc->kind == DF_CSV_INT16) { narrow.i16 = (int16_t)i; value = &narrow.i16; }
        else                               { narrow.i32 = (int32_t)i; value = &narrow.i32; }
    } else if (pc->kind == DF_CSV_INT) {
        ok = df__csv_parse_i64(s, len, &i);
        if (ok && i == 0 && memchr(s, '-', len))
            pc->neg_zero = true;
    } else {
        ok = df__parse_time_span(s, len, o->drop_fraction, &i);
        if (ok && pc->kind == DF_CSV_DATE) {
            ok = df__time_to_days(i, &narrow.i32);     /* a date has no time of day */
            value = &narrow.i32;
        }
    }

    if (!ok) {
        if (pc->forced && o->bad_as_null) {
            void *next = df__col_push_null(pc->col, esz);
            if (!next) return false;
            pc->col = next;
            return true;
        }
        *bad = true;
        return false;
    }

    if (df_len(pc->col) == df_cap(pc->col)) {
        void *next = df__col_grow(pc->col, df_len(pc->col) + 1, esz);
        if (!next) return false;
        pc->col = next;
    }
    df_col_hdr *h = df__hdr(pc->col);
    memcpy((char *)pc->col + h->len * esz, value, esz);
    h->len++;

    return true;
}

/* An upper bound on the number of data rows: one more than the line breaks.
 * It costs one quick scan and lets every column get its full size at once. */
static size_t df__csv_count_lines(df__src *s, size_t enough)
{
    size_t lines = 1;
    bool cr = false;               /* the last chunk ended in \r */

    /* With enough set, stop once that many lines are seen: the caller reads no more. */
    while ((!enough || lines <= enough) && df__src_fill(s)) {
        const char *p = s->p;
        size_t n = (size_t)(s->end - s->p);
        if (n == 0)
            continue;

        if (cr && p[0] == '\n')
            lines--;              /* the \r of this pair was counted */
        /* Byte counters let the compiler count 16 or more bytes at a time.
         * A block of 255 cannot overflow them. */
        size_t breaks = 0, pairs = 0, i = 0;
        while (i + 1 < n) {
            size_t stop = n - 1 - i > DF__CSV_LINE_BLOCK ? i + DF__CSV_LINE_BLOCK : n - 1;
            uint8_t b = 0, q = 0;
            for (; i < stop; i++) {
                b = (uint8_t)(b + (uint8_t)((p[i] == '\n') | (p[i] == '\r')));
                q = (uint8_t)(q + (uint8_t)((p[i] == '\r') & (p[i + 1] == '\n')));
            }
            breaks += b;
            pairs += q;                          /* \r\n is one break */
        }
        breaks += (size_t)((p[n - 1] == '\n') | (p[n - 1] == '\r'));

        lines += breaks - pairs;
        cr = p[n - 1] == '\r';
        s->p = s->end;
    }
    return lines;
}

/* The usual field of a number column: [-]digits[.digits], then the delimiter or a
 * line break, all inside the current chunk. Parse and store it in one scan.
 * False means nothing was read, and the general code handles the field. */
static bool df__csv_number(df__src *s, df__csv_col *pc, char delim, bool *eol)
{
    const char *p = s->p, *end = s->end;
    if (p >= end)
        return false;

    bool neg = *p == '-';
    p += neg;

    uint64_t m = 0;
    const char *first = p;
    while (p < end && (unsigned)((unsigned char)*p - '0') <= 9)
        m = m * 10 + (uint64_t)(*p++ - '0');
    size_t digits = (size_t)(p - first);
    if (digits == 0)
        return false;

    size_t frac = 0;
    if (pc->kind == DF_CSV_FLOAT && p < end && *p == '.') {
        const char *dot = ++p;
        while (p < end && (unsigned)((unsigned char)*p - '0') <= 9)
            m = m * 10 + (uint64_t)(*p++ - '0');
        frac = (size_t)(p - dot);
    }

    /* 18 digits cannot overflow m. */
    if (p >= end || digits + frac > 18 || (*p != delim && *p != '\n' && *p != '\r'))
        return false;

    df_col_hdr *h = df__hdr(pc->col);
    if (h->len >= h->cap)
        return false;

    if (pc->kind == DF_CSV_FLOAT) {
        if (m > (1ULL << 53))
            return false;       /* not exact: let strtod round it */
        double v = (double)m / df__pow10[frac];
        ((double *)pc->col)[h->len++] = neg ? -v : v;
    } else {
        if (neg && m == 0)
            return false;       /* the general code remembers a "-0" */
        ((int64_t *)pc->col)[h->len++] = neg ? -(int64_t)m : (int64_t)m;
    }

    s->p = p;
    if (*p == delim) {
        s->p++;
        *eol = false;
    } else {
        *eol = true;
        df__eat_eol(s);
    }
    return true;
}

/* Push nulls for the rows before the first value of a column. */
static bool df__csv_start_col(df__csv_col *pc, const char *name, size_t cap, size_t rows)
{
    if (!df__csv_alloc_col(pc, name, cap))
        return false;

    size_t esz = df__hdr(pc->col)->elem_size;
    for (size_t r = 0; r < rows; r++) {
        void *next = df__col_push_null(pc->col, esz);
        if (!next) return false;
        pc->col = next;
    }
    return true;
}

/* An integer column met a decimal: turn its values into doubles in place. */
static void df__csv_int_to_float(df__csv_col *pc)
{
    df_col_hdr *h = df__hdr(pc->col);
    int64_t *iv = (int64_t *)pc->col;
    double *fv = (double *)pc->col;
    for (size_t r = 0; r < h->len; r++)
        fv[r] = (double)iv[r];

    h->type = df__type((double)0);
    h->is_flt = true;
    pc->kind = DF_CSV_FLOAT;
}

/* One pass over the data rows. With only == NULL, every used column is read and
 * its type follows the values. Otherwise the columns in "only" are read again. */
typedef struct {
    df__src           *s;
    df__csv_buf       *cell;
    df__csv_col       *plan;
    char *const       *headers;
    size_t             ncols;
    const df_csv_opts *o;
    size_t             cap;        /* room that each new column gets */
    const bool        *only;
    size_t             row;
    const char        *why;        /* what is wrong with the text; NULL means out of memory */
    bool               reported;   /* the error message is already set */
    size_t             base;       /* rows before this pass, for messages */
} df__csv_pass;

typedef enum {
    DF__CSV_OK,       /* the field is dealt with */
    DF__CSV_PUSH,     /* the column is ready for the value */
    DF__CSV_FAIL      /* stop: the error is set, or df__csv_pass.why says why */
} df__csv_step;

static df__csv_step df__csv_push(df__csv_pass *p, df__csv_col *pc, size_t c, bool quoted)
{
    bool bad = false;
    if (df__csv_push_cell(pc, p->cell->data, p->cell->len, quoted, p->o, &bad))
        return DF__CSV_OK;

    if (bad) {
        df__set_error("CSV data row %zu, column '%s': '%.40s' does not fit the type",
                      p->base + p->row + 1, p->headers[c], p->cell->data);
        p->reported = true;
    }
    return DF__CSV_FAIL;       /* otherwise: out of memory */
}

/* Drop what was read so far: the column is read again, alone, as "kind". */
static void df__csv_read_again(df__csv_col *pc, uint8_t kind)
{
    df__col_free(pc->col);
    pc->col = NULL;
    pc->redo = true;
    pc->redo_kind = kind;
}

/* The type that a column needs after it has seen this field. */
static uint8_t df__csv_kind_after(const df__csv_pass *p, uint8_t kind, bool quoted)
{
    if (quoted && !p->o->infer_quoted)
        return DF_CSV_STRING;
    if (df__csv_is_null_with(p->cell->data, p->cell->len, false, p->o->na_values))
        return kind;

    return df__csv_promote(kind, p->cell->data, p->cell->len);
}

/* Change the column type if this field needs it. */
static df__csv_step df__csv_retype(df__csv_pass *p, df__csv_col *pc, size_t c, bool quoted)
{
    uint8_t kind = df__csv_kind_after(p, pc->kind, quoted);

    if (quoted && p->o->infer_quoted && !pc->col
        && df__csv_is_null_with(p->cell->data, p->cell->len, false, p->o->na_values))
        pc->quoted_null = true;

    if (kind != pc->kind) {
        if (!pc->col && kind == DF_CSV_STRING && pc->quoted_null) {
            /* Those quoted fields were text after all. */
            df__csv_read_again(pc, DF_CSV_STRING);
            return DF__CSV_OK;
        }
        if (!pc->col) {
            pc->kind = kind;
            if (!df__csv_start_col(pc, p->headers[c], p->cap, p->row))
                return DF__CSV_FAIL;
        } else if (pc->kind == DF_CSV_INT && kind == DF_CSV_FLOAT && !pc->neg_zero) {
            df__csv_int_to_float(pc);
        } else {
            /* Numbers so far, then text (or a -0 before a decimal). */
            df__csv_read_again(pc, kind);
            return DF__CSV_OK;
        }
    }

    return pc->col ? DF__CSV_PUSH : DF__CSV_OK;   /* no column: still only nulls */
}

/* True if the value can go in with one parse, without checking the type first. */
static bool df__csv_settled(const df__csv_pass *p, const df__csv_col *pc, bool quoted)
{
    if (p->only || pc->forced || !pc->col)
        return false;
    if (pc->kind != DF_CSV_STRING && quoted && !p->o->infer_quoted)
        return false;

    /* A huge integer turns a float column into text, so check those first. */
    return !(pc->kind == DF_CSV_FLOAT && p->cell->len >= 19
             && df__csv_is_digits(p->cell->data, p->cell->len)
             && !df__csv_parse_i64(p->cell->data, p->cell->len, NULL));
}

static df__csv_step df__csv_value(df__csv_pass *p, df__csv_col *pc, size_t c, bool quoted)
{
    if (df__csv_settled(p, pc, quoted)) {
        bool bad = false;
        if (df__csv_push_cell(pc, p->cell->data, p->cell->len, quoted, p->o, &bad))
            return DF__CSV_OK;
        if (!bad)
            return DF__CSV_FAIL;
    }

    if (!p->only && !pc->forced) {
        df__csv_step step = df__csv_retype(p, pc, c, quoted);
        if (step != DF__CSV_PUSH)
            return step;
    }

    return df__csv_push(p, pc, c, quoted);
}

/* Read field c of the current row and put it where it belongs. */
static bool df__csv_field(df__csv_pass *p, size_t c, bool *eol)
{
    df__csv_col *pc = c < p->ncols ? &p->plan[c] : NULL;
    bool want = pc && pc->use && (p->only ? p->only[c] : !pc->redo);
    /* A column to be read again as a decimal can still turn out to be text. */
    bool watch = !p->only && pc && pc->use && pc->redo && pc->redo_kind != DF_CSV_STRING;
    bool extra = !p->only && !pc;
    bool quoted = false;

    if (!df__csv_next(p->s, p->cell, p->o, want || watch || extra, &quoted, eol, &p->why))
        return false;

    if (extra && (p->cell->len || quoted)) {
        p->why = "more fields than the header";
        return false;
    }
    if (watch)
        pc->redo_kind = df__csv_kind_after(p, pc->redo_kind, quoted);

    return !want || df__csv_value(p, pc, c, quoted) != DF__CSV_FAIL;
}

/* A short row: the missing fields are nulls. */
static bool df__csv_pad_row(df__csv_pass *p, size_t c)
{
    for (; c < p->ncols; c++) {
        df__csv_col *pc = &p->plan[c];
        bool want = pc->use && (p->only ? p->only[c] : !pc->redo);
        bool bad = false;
        if (want && pc->col && !df__csv_push_cell(pc, "", 0, false, p->o, &bad)) {
            df__set_error("CSV: out of memory");
            return false;
        }
    }
    return true;
}

/* Skip a field of a column nobody reads, when it is plain: no quote, no NUL byte, and it
 * ends inside the buffer. False leaves everything as it was, for the general code. */
static bool df__csv_skip(df__src *s, char delim, bool *eol)
{
    const char *q = s->p, *e = s->end;
    if (q >= e || *q == '"')
        return false;

    q = df__csv_scan(q, e, delim);
    if (q >= e || *q == '\0')
        return false;

    s->p = q;
    if (*q == delim) {
        s->p++;
        *eol = false;
    } else {
        *eol = true;
        df__eat_eol(s);
    }
    return true;
}

/* An empty field in a column that already has its type is a null. Take it here, without
 * copying it, when it is plain: the column is not forced to a type and no error can come
 * from a null. False leaves everything as it was. */
static bool df__csv_empty(df__src *s, df__csv_col *pc, char delim, bool *eol)
{
    const char *q = s->p;
    if (q >= s->end || (*q != delim && *q != '\n' && *q != '\r'))
        return false;

    void *next = df__col_push_null(pc->col, df__hdr(pc->col)->elem_size);
    if (!next)
        return false;

    pc->col = next;
    if (*q == delim) {
        s->p = q + 1;
        *eol = false;
    } else {
        *eol = true;
        df__eat_eol(s);
    }
    return true;
}

/* A plain, unquoted text field in a text column that has its type: copy it from the buffer
 * once, without going through the cell. False leaves everything as it was. */
static bool df__csv_text(df__src *s, df__csv_col *pc, char delim, bool *eol)
{
    const char *p = s->p, *end = s->end;
    if (p >= end || *p == '"')
        return false;

    const char *q = df__csv_scan(p, end, delim);
    if (q >= end || *q == '\0')
        return false;

    size_t len = (size_t)(q - p);
    if (len <= 4 || *p == ' ' || *p == '\t') {
        if (df__csv_is_null_with(p, len, false, NULL))
            return false;               /* the general code pushes the null */
    }

    df_col_hdr *h = df__hdr(pc->col);
    if (h->len >= h->cap)
        return false;

    char *text = df__pool_get_n(&pc->pool, p, len);
    if (!text)
        return false;

    ((char **)pc->col)[h->len++] = text;
    s->p = q;
    if (*q == delim) {
        s->p++;
        *eol = false;
    } else {
        *eol = true;
        df__eat_eol(s);
    }
    return true;
}

static bool df__csv_rows(df__csv_pass *p, size_t limit, size_t *out_rows)
{
    const df_csv_opts *o = p->o;
    /* Custom null words or skipped spaces need the general code. */
    bool plain = !p->only && !o->na_values && !o->skip_space
              && o->delim != '.' && o->delim != '-' && !(o->delim >= '0' && o->delim <= '9');

    p->row = 0;
    p->why = NULL;
    p->reported = false;

    while (p->row < limit && df__peek(p->s) != EOF) {
        /* With one column, an empty line is a null row. */
        int first = df__peek(p->s);
        if (p->ncols > 1 && (first == '\r' || first == '\n')) {
            p->s->p++;
            continue;
        }

        size_t c = 0;
        bool eol = false;
        do {
            df__csv_col *pc = c < p->ncols ? &p->plan[c] : NULL;
            bool number = plain && pc && pc->use && !pc->redo && pc->col
                       && (pc->kind == DF_CSV_INT || pc->kind == DF_CSV_FLOAT);

            bool unused = plain && pc && !pc->use;
            bool typed = plain && pc && pc->use && !pc->redo && pc->col && !pc->forced;
            bool text = typed && pc->kind == DF_CSV_STRING;

            if (!(unused && df__csv_skip(p->s, o->delim, &eol))
                && !(number && df__csv_number(p->s, pc, o->delim, &eol))
                && !(text && df__csv_text(p->s, pc, o->delim, &eol))
                && !(typed && df__csv_empty(p->s, pc, o->delim, &eol))
                && !df__csv_field(p, c, &eol))
                goto fail;
            c++;
        } while (!eol);

        if (!df__csv_pad_row(p, c))
            return false;
        p->row++;
    }

    *out_rows = p->row;
    return true;

fail:
    if (p->why)
        df__set_error("CSV data row %zu: %s", p->base + p->row + 1, p->why);
    else if (!p->reported)
        df__set_error("CSV: out of memory");

    return false;
}

/* Go back to the first data row. */
static bool df__csv_restart(df__src *s, df__csv_buf *cell, const df_csv_opts *o)
{
    if (!df__csv_preamble(s, o))
        return false;

    char **again = df__csv_read_header(s, cell, o);
    bool ok = again != NULL;
    df_col_free(again);
    return ok;
}

/* After the first pass: choose the columns to read again, and give a column with
 * no value its type. redo[c] is set for the columns to read again. */
static bool df__csv_finish_types(df__csv_pass *p, size_t nrows, bool *redo, bool *any_redo)
{
    for (size_t c = 0; c < p->ncols; c++) {
        df__csv_col *pc = &p->plan[c];
        if (pc->use && !pc->col && !pc->redo && pc->quoted_null)
            df__csv_read_again(pc, DF_CSV_STRING);
        if (pc->redo) {
            pc->kind = pc->redo_kind;
            *any_redo = redo[c] = true;
        }
        /* A column with no value at all is text. A column read again starts empty. */
        if (pc->use && !pc->col
            && !df__csv_start_col(pc, p->headers[c], nrows, pc->redo ? 0 : nrows)) {
            df__set_error("CSV: out of memory");
            return false;
        }
    }
    return true;
}

/* Count the line breaks, read the rows once, and read again the columns whose
 * type turned out to be text after they held numbers. */
static bool df__csv_load(df__csv_pass *p, bool *redo, size_t *limit, size_t *nrows)
{
    *limit = df__csv_count_lines(p->s, p->o->max_rows);
    if (p->o->max_rows && p->o->max_rows < *limit)
        *limit = p->o->max_rows;
    p->cap = *limit;

    for (size_t c = 0; c < p->ncols; c++) {
        df__csv_col *pc = &p->plan[c];
        if (pc->use && pc->forced && !df__csv_alloc_col(pc, p->headers[c], *limit)) {
            df__set_error("CSV: out of memory");
            return false;
        }
    }

    bool any_redo = false;
    if (!df__csv_restart(p->s, p->cell, p->o) || !df__csv_rows(p, *limit, nrows)
        || !df__csv_finish_types(p, *nrows, redo, &any_redo))
        return false;

    if (any_redo) {
        size_t again = 0;
        p->cap = *nrows;
        p->only = redo;
        if (!df__csv_restart(p->s, p->cell, p->o) || !df__csv_rows(p, *nrows, &again))
            return false;
    }

    if (p->s->fp && ferror(p->s->fp)) {
        df__set_error("CSV: read error");
        return false;
    }
    return true;
}

static df_t *df__csv_read_where(df__src *s, df_csv_opts o);

static df_t *df__csv_read(df__src *s, df_csv_opts o)
{
    if (o.where && o.where[0].col)
        return df__csv_read_where(s, o);

    if (!o.delim)
        o.delim = ',';
    if (o.delim == '"' || o.delim == '\n' || o.delim == '\r') {
        df__set_error("CSV: delim cannot be a quote or a line break");
        return NULL;
    }

    df__csv_buf cell = {0};
    df__csv_pass p = { .s = s, .cell = &cell, .o = &o };
    char **headers = NULL;
    void **cols = NULL;
    bool *redo = NULL;
    df_t *df = NULL;
    size_t limit = 0, nrows = 0, nout = 0;

    if (!df__csv_preamble(s, &o))
        goto done;
    headers = df__csv_read_header(s, &cell, &o);
    if (!headers)
        goto done;

    p.headers = headers;
    p.ncols = df_len(headers);
    p.plan = (df__csv_col *)DF_CALLOC(p.ncols, sizeof(*p.plan));
    cols = (void **)DF_CALLOC(p.ncols, sizeof(*cols));
    redo = (bool *)DF_CALLOC(p.ncols, sizeof(*redo));
    if (!p.plan || !cols || !redo) {
        df__set_error("CSV: out of memory");
        goto done;
    }
    if (!df__csv_plan(p.plan, headers, p.ncols, &o) || !df__csv_load(&p, redo, &limit, &nrows))
        goto done;

    for (size_t c = 0; c < p.ncols; c++) {
        if (p.plan[c].use) {
            cols[nout++] = p.plan[c].col;
            p.plan[c].col = NULL;
        }
    }
    df = df__from_cols(cols, nout);   /* frees the columns on failure */

    /* Quoted line breaks make the line count too high: give back the spare room. */
    if (df && limit > nrows + nrows / 8 + 16)
        df_shrink(df);

done:
    for (size_t c = 0; p.plan && c < p.ncols; c++) {
        df__pool_free(&p.plan[c].pool);
        df__col_free(p.plan[c].col);
    }
    DF_FREE(p.plan);
    DF_FREE(cols);
    DF_FREE(redo);
    df_col_free(headers);
    DF_FREE(cell.data);

    return df;
}

DF_API df_t *df__read_csv_mem_opts(const char *buf, size_t len, df_csv_opts opts)
{
    if (!buf || len == 0) {
        df__set_error("CSV: the input is empty");
        return NULL;
    }

    df__src s = { .mem = buf, .mem_len = len };
    return df__csv_read(&s, opts);
}

DF_API df_t *df__read_csv_opts(const char *path, df_csv_opts opts)
{
    if (!path) {
        df__set_error("CSV: no path");
        return NULL;
    }

    df__src s;
    if (!df__src_open(&s, path, "df_read_csv_mem"))
        return NULL;

    df_t *df = df__csv_read(&s, opts);
    df__src_close(&s);

    return df;
}

DF_API df_t *df_read_csv_mem(const char *buf, size_t len)
{
    return df__read_csv_mem_opts(buf, len, (df_csv_opts){0});
}

DF_API df_t *df_read_csv(const char *path)
{
    return df__read_csv_opts(path, (df_csv_opts){0});
}
