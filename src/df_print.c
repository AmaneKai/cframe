#include "df_api.h"
#include "df_internal.h"
#include <stdint.h>
#include <stdio.h>
#include <string.h>

typedef struct {
    size_t width;
    bool   right;
} df__col_meta;


static int df__u8_dec(const char *s, size_t rem, uint32_t *cp)
{
    if (rem == 0) { *cp = 0; return 0; }

    unsigned char c = (unsigned char)s[0];
    if (c < 0x80) { *cp = c; return 1; }

    int len = c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : c >= 0xC2 ? 2 : 0;
    if (!len || (size_t)len > rem || c > 0xF4) { *cp = 0xFFFD; return 1; }

    uint32_t val = c & (0xFFu >> (len + 1));
    for (int j = 1; j < len; j++) {
        if (((unsigned char)s[j] & 0xC0) != 0x80) { *cp = 0xFFFD; return 1; }
        val = (val << 6) | ((unsigned char)s[j] & 0x3F);
    }
    if ((len == 3 && val < 0x800) || (len == 4 && val < 0x10000) ||
        (val >= 0xD800 && val <= 0xDFFF) || val > 0x10FFFF) {
        *cp = 0xFFFD;
        return 1;
    }
    *cp = val;

    return len;
}

static int df__u8_in_ranges(uint32_t cp, const uint32_t (*r)[2], size_t n)
{
    for (size_t j = 0; j < n; j++)
        if (cp >= r[j][0] && cp <= r[j][1]) return 1;
    return 0;
}

static int df__u8_cp_width(uint32_t cp)
{
    static const uint32_t zero[][2] = {
        {0x0300, 0x036F}, {0x200B, 0x200F}, {0x20D0, 0x20FF}, {0xFE00, 0xFE0F},
    };
    static const uint32_t wide[][2] = {
        {0x1100, 0x115F}, {0x2E80, 0x303E}, {0x3041, 0x33FF}, {0x3400, 0x4DBF},
        {0x4E00, 0x9FFF}, {0xA000, 0xA4CF}, {0xAC00, 0xD7A3}, {0xF900, 0xFAFF},
        {0xFE30, 0xFE6F}, {0xFF00, 0xFF60}, {0xFFE0, 0xFFE6}, {0x1F300, 0x1F64F},
        {0x1F900, 0x1F9FF}, {0x20000, 0x3FFFD},
    };

    if (cp < 0x0300) return 1;
    if (df__u8_in_ranges(cp, zero, sizeof(zero) / sizeof(*zero))) return 0;
    return df__u8_in_ranges(cp, wide, sizeof(wide) / sizeof(*wide)) ? 2 : 1;
}

static size_t df__u8_width(const char *s)
{
    if (!s) return 0;
    size_t n = strlen(s), w = 0;
    for (size_t i = 0; i < n;) {
        uint32_t cp;
        i += (size_t)df__u8_dec(s + i, n - i, &cp);
        if (cp == '\n' || cp == '\r' || cp == '\t') { w += 2; continue; }
        w += (size_t)df__u8_cp_width(cp);
    }
    return w;
}

static const char *df__cell_str(const void *col, size_t r, char *num_buf, size_t cap,
                                const df_print_opts *o)
{
    const df_col_hdr *h = df__hdr(col);
    if (r >= h->len || df_is_null(col, r))
        return "NULL";

    const char *p = (const char *)col + r * h->elem_size;

    if (h->own_ptrs) {
        const char *s = *(const char *const *)p;
        return s ? s : "";
    }

    if (h->time_kind) {
        df__format_time(num_buf, cap, df__load_i64(p, h->elem_size), h->time_kind);
        return num_buf;
    }

    if (h->is_flt) {
        double v = (h->elem_size == 8) ? *(const double *)p : (double)*(const float *)p;
        double mag = v < 0 ? -v : v;
        if (o->float_decimals) {
            df__format_fixed(num_buf, cap, v, o->float_decimals, o->thousands_sep);
            return num_buf;
        }
        /* %.2f of a huge value needs up to 312 characters: use %g instead.
         * %.2f also shows a small value as 0.00. */
        const char *fmt = mag >= 1e15 ? "%.6g" : (mag > 0 && mag < 0.01) ? "%.3g" : "%.2f";
        snprintf(num_buf, cap, fmt, v);
        df__group_digits(num_buf, cap, o->thousands_sep);
        return num_buf;
    }

    if (h->type != DF_T_OTHER && h->is_uns &&
        (h->elem_size == 8 || h->elem_size == 4 || h->elem_size == 2 || h->elem_size == 1)) {
        uint64_t v = (h->elem_size == 8) ? *(const uint64_t *)p :
                     (h->elem_size == 4) ? *(const uint32_t *)p :
                     (h->elem_size == 2) ? *(const uint16_t *)p :
                                           *(const uint8_t  *)p;
        snprintf(num_buf, cap, "%llu", (unsigned long long)v);
        if (h->type != DF_T_BOOL)
            df__group_digits(num_buf, cap, o->thousands_sep);
        return num_buf;
    }

    if (h->type != DF_T_OTHER &&
        (h->elem_size == 8 || h->elem_size == 4 || h->elem_size == 2 || h->elem_size == 1)) {
        int64_t v = (h->elem_size == 8) ? *(const int64_t *)p :
                    (h->elem_size == 4) ? *(const int32_t *)p :
                    (h->elem_size == 2) ? *(const int16_t *)p :
                                          *(const int8_t  *)p;
        snprintf(num_buf, cap, "%lld", (long long)v);
        df__group_digits(num_buf, cap, o->thousands_sep);
        return num_buf;
    }

    snprintf(num_buf, cap, "<%zub>", h->elem_size);
    return num_buf;
}

static void df__sep(const df__col_meta *m, size_t ncols)
{
    for (size_t c = 0; c < ncols; c++) {
        putchar('+');
        for (size_t i = 0; i < m[c].width + 2; i++) putchar('-');
    }
    puts("+");
}

static void df__print_cell(const char *s, size_t width, bool right)
{
    size_t w   = df__u8_width(s);
    size_t pad = width > w ? width - w : 0;

    putchar(' ');
    if (right)  for (size_t i = 0; i < pad; i++) putchar(' ');
    for (const char *p = s; *p; p++) {
        if (*p == '\n')      fputs("\\n", stdout);
        else if (*p == '\r') fputs("\\r", stdout);
        else if (*p == '\t') fputs("\\t", stdout);
        else                 putchar(*p);
    }
    if (!right) for (size_t i = 0; i < pad; i++) putchar(' ');
    fputs(" |", stdout);
}

DF_API void df_print(const df_t *df, size_t max_rows)
{
    df_print_with(df, (df_print_opts){ .max_rows = max_rows });
}

DF_API void df_print_with(const df_t *df, df_print_opts opts)
{
    size_t max_rows = opts.max_rows;
    if (!df || !df->ncols) {
        puts("[empty dataframe]");
        return;
    }

    size_t nrows = df_nrows(df);
    size_t show  = (max_rows && max_rows < nrows) ? max_rows : nrows;
    df__col_meta *m = (df__col_meta *)DF_CALLOC(df->ncols, sizeof(df__col_meta));
    if (!m) return;

    char num_buf[96];
    for (size_t c = 0; c < df->ncols; c++) {
        const void *col  = df->cols[c];
        const char *name = df_col_name(col);
        m[c].width = df__u8_width(name ? name : "");
        m[c].right = !df__hdr(col)->own_ptrs;

        df_print_opts one = opts;
        if (!df__groups_digits(col, opts.group_cols))
            one.thousands_sep = 0;
        for (size_t r = 0; r < show; r++) {
            const char *s = df__cell_str(col, r, num_buf, sizeof(num_buf), &one);
            size_t w = df__u8_width(s);
            if (w > m[c].width) m[c].width = w;
        }
    }

    df__sep(m, df->ncols);
    putchar('|');
    for (size_t c = 0; c < df->ncols; c++)
        df__print_cell(df_col_name(df->cols[c]) ? df_col_name(df->cols[c]) : "", m[c].width, m[c].right);
    putchar('\n');
    df__sep(m, df->ncols);

    for (size_t r = 0; r < show; r++) {
        putchar('|');
        for (size_t c = 0; c < df->ncols; c++) {
            df_print_opts one = opts;
            if (!df__groups_digits(df->cols[c], opts.group_cols))
                one.thousands_sep = 0;
            const char *s = df__cell_str(df->cols[c], r, num_buf, sizeof(num_buf), &one);
            df__print_cell(s, m[c].width, m[c].right);
        }
        putchar('\n');
    }

    df__sep(m, df->ncols);
    printf("[%zu rows x %zu cols]\n", nrows, df->ncols);
    DF_FREE(m);
}
