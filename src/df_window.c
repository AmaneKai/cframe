#include "df_api.h"
#include "df_internal.h"
#include <math.h>
#include <string.h>

/*
 * Window functions: one result for each row, computed from the rows of its
 * group in their current order. Sort first to choose that order.
 */

enum {
    DF__WIN_RADIX_MIN = 128,
};

/* The rows of each group side by side: rows[start[g]] .. rows[start[g + 1] - 1],
 * in their current order. */
typedef struct {
    size_t *rows;
    size_t *start;
    size_t  ngroups;
} df__groups;

static bool df__groups_make(const df_t *df, const char *const *by, df__groups *g)
{
    if (!df || !g)
        return false;

    size_t nrows = df_nrows(df), nkeys = df__count_names(by);
    size_t *gid = (size_t *)DF_CALLOC(nrows ? nrows : 1, sizeof(size_t));
    size_t *rep = (size_t *)DF_MALLOC((nrows ? nrows : 1) * sizeof(size_t));
    void **keys = (void **)DF_MALLOC((nkeys ? nkeys : 1) * sizeof(void *));
    bool ok = gid && rep && keys;

    g->ngroups = nrows ? 1 : 0;                /* without keys: one group */
    for (size_t k = 0; ok && k < nkeys; k++) {
        size_t at = df__agg_find_col(df, by[k]);
        if (at == SIZE_MAX) {
            df__set_error("df_window: no column '%s'", by[k]);
            ok = false;
        } else {
            keys[k] = df->cols[at];
        }
    }
    if (ok && nkeys && !df__group_rows(keys, nkeys, nrows, gid, rep, &g->ngroups))
        ok = false;

    g->rows = ok ? (size_t *)DF_MALLOC((nrows ? nrows : 1) * sizeof(size_t)) : NULL;
    g->start = ok ? (size_t *)DF_CALLOC(g->ngroups + 2, sizeof(size_t)) : NULL;
    ok = ok && g->rows && g->start;

    if (ok) {
        for (size_t r = 0; r < nrows; r++)
            g->start[gid[r] + 2]++;
        for (size_t i = 2; i < g->ngroups + 2; i++)
            g->start[i] += g->start[i - 1];
        for (size_t r = 0; r < nrows; r++)
            g->rows[g->start[gid[r] + 1]++] = r;   /* start[g + 1] ends at the group's end */
    }

    DF_FREE(gid);
    DF_FREE(rep);
    DF_FREE(keys);
    return ok;
}

static void df__groups_free(df__groups *g)
{
    DF_FREE(g->rows);
    DF_FREE(g->start);
}

/* A result column with every row null, to be filled in. */
static void *df__window_col(size_t n, size_t esz, df_type type, bool is_flt)
{
    void *col = df__col_grow(NULL, n, esz);
    if (!col)
        return NULL;

    df_col_hdr *h = df__hdr(col);
    h->type = type;
    h->is_flt = is_flt;
    h->valid = (uint8_t *)DF_CALLOC(h->cap, 1);
    if (!h->valid) {
        df__col_free(col);
        return NULL;
    }
    h->valid_cap = h->cap;
    h->len = n;
    h->null_count = n;
    memset(col, 0, n * esz);
    return col;
}

static void df__window_set(void *col, size_t row, const void *value)
{
    df_col_hdr *h = df__hdr(col);
    memcpy((char *)col + row * h->elem_size, value, h->elem_size);
    h->valid[row] = 1;
    if (h->null_count > 0)
        h->null_count--;
}

/* A result column of whole numbers: int64_t, or the type of a date column if the
 * result is one of its values (a minimum or maximum). */
static void *df__window_int_col(const void *src, size_t n, bool keep_time)
{
    const df_col_hdr *sh = df__hdr(src);
    if (keep_time && sh->time_kind) {
        void *col = df__window_col(n, sh->elem_size, sh->type, false);
        if (col)
            df__hdr(col)->time_kind = sh->time_kind;
        return col;
    }
    return df__window_col(n, sizeof(int64_t), df__type((int64_t)0), false);
}

static void df__window_set_int(void *col, size_t row, int64_t v)
{
    df_col_hdr *h = df__hdr(col);
    df__store_i64((char *)col + row * h->elem_size, h->elem_size, v);
    h->valid[row] = 1;
    if (h->null_count > 0)
        h->null_count--;
}

/* A value that takes part: not null, and not NaN. */
static bool df__window_value(const void *src, size_t r, double *out)
{
    if (df_is_null(src, r))
        return false;
    *out = df__col_val_f64(src, r);
    return *out == *out;
}

static bool df__window_running_group(void *col, const void *src, df_window_op op, bool exact,
                                     const size_t *rows, size_t lo, size_t hi)
{
    int64_t iacc = 0;
    double facc = 0.0;
    bool any = false;

    for (size_t i = lo; i < hi; i++) {
        size_t r = rows[i];
        double x;
        if (!df__window_value(src, r, &x))
            continue;                       /* the result stays null */

        if (exact) {
            int64_t v = 0;
            bool fits = df__col_val_i64(src, r, &v);
            if (fits && op == DF_WIN_SUM)
                fits = df__add_i64(&iacc, v);
            else if (fits && (!any || (op == DF_WIN_MIN ? v < iacc : v > iacc)))
                iacc = v;
            if (!fits) {
                df__set_error("df_window: integer overflow");
                return false;
            }
            df__window_set_int(col, r, iacc);
        } else {
            if (op == DF_WIN_SUM)
                facc += x;
            else if (!any || (op == DF_WIN_MIN ? x < facc : x > facc))
                facc = x;
            df__window_set(col, r, &facc);
        }
        any = true;
    }
    return true;
}

/* Running sum, minimum or maximum. Integer columns give exact int64_t results. */
static void *df__window_running(const void *src, df_window_op op, const df__groups *g, size_t n)
{
    bool exact = df__col_is_int(src);
    void *col = exact ? df__window_int_col(src, n, op != DF_WIN_SUM)
                      : df__window_col(n, sizeof(double), DF_T_DOUBLE, true);
    if (!col)
        return NULL;

    for (size_t gr = 0; gr < g->ngroups; gr++) {
        if (!df__window_running_group(col, src, op, exact, g->rows,
                                      g->start[gr], g->start[gr + 1])) {
            df__col_free(col);
            return NULL;
        }
    }
    return col;
}

/* Two-stack queue for rolling sum/mean without subtraction. */
typedef struct {
    double  *in_val;
    uint8_t *in_ok;
    double  *out_sum;
    size_t  *out_cnt;
    size_t   in_len;
    size_t   out_len;
    size_t   in_cnt;
    double   in_sum;
} df__roll_q;

static void df__roll_pop_front(df__roll_q *q)
{
    if (q->out_len == 0) {
        double sum = 0.0;
        size_t cnt = 0;
        while (q->in_len > 0) {
            q->in_len--;
            if (q->in_ok[q->in_len]) {
                sum += q->in_val[q->in_len];
                cnt++;
            }
            q->out_sum[q->out_len] = sum;
            q->out_cnt[q->out_len] = cnt;
            q->out_len++;
        }
        q->in_sum = 0.0;
        q->in_cnt = 0;
    }
    q->out_len--;
}

static void df__roll_group(void *col, const void *src, df_window_op op, size_t size,
                           const size_t *rows, size_t lo, size_t hi, df__roll_q *q)
{
    q->in_len = q->out_len = q->in_cnt = 0;
    q->in_sum = 0.0;

    for (size_t i = lo; i < hi; i++) {
        if (q->in_len + q->out_len == size)
            df__roll_pop_front(q);

        double x = 0.0;
        bool ok = df__window_value(src, rows[i], &x);
        q->in_val[q->in_len] = x;
        q->in_ok[q->in_len] = ok ? 1 : 0;
        q->in_len++;
        if (ok) {
            q->in_sum += x;
            q->in_cnt++;
        }

        size_t total_cnt = q->in_cnt + (q->out_len ? q->out_cnt[q->out_len - 1] : 0);
        if (total_cnt != size)
            continue;

        double sum = q->out_len
            ? (q->in_len ? q->out_sum[q->out_len - 1] + q->in_sum : q->out_sum[q->out_len - 1])
            : q->in_sum;
        double result = op == DF_WIN_ROLLING_MEAN ? sum / (double)size : sum;
        df__window_set(col, rows[i], &result);
    }
}

/* The sum or mean of the last `size` rows of the group. Null until that many
 * values are present, as pandas does. Uses a two-stack queue so values leave
 * without subtraction (no Inf or cancellation poisoning). */
static void *df__window_rolling(const void *src, df_window_op op, size_t size,
                                const df__groups *g, size_t n)
{
    void *col = df__window_col(n, sizeof(double), DF_T_DOUBLE, true);
    if (!col)
        return NULL;

    size_t max_glen = 0;
    for (size_t gr = 0; gr < g->ngroups; gr++) {
        size_t glen = g->start[gr + 1] - g->start[gr];
        if (glen > max_glen)
            max_glen = glen;
    }
    if (size > max_glen)
        return col;

    df__roll_q q = {
        .in_val  = (double *)DF_MALLOC(size * sizeof(double)),
        .in_ok   = (uint8_t *)DF_MALLOC(size),
        .out_sum = (double *)DF_MALLOC(size * sizeof(double)),
        .out_cnt = (size_t *)DF_MALLOC(size * sizeof(size_t)),
    };
    if (!q.in_val || !q.in_ok || !q.out_sum || !q.out_cnt) {
        DF_FREE(q.in_val); DF_FREE(q.in_ok); DF_FREE(q.out_sum); DF_FREE(q.out_cnt);
        df__col_free(col);
        return NULL;
    }

    for (size_t gr = 0; gr < g->ngroups; gr++) {
        size_t lo = g->start[gr], hi = g->start[gr + 1];
        if (hi - lo >= size)
            df__roll_group(col, src, op, size, g->rows, lo, hi, &q);
    }

    DF_FREE(q.in_val);
    DF_FREE(q.in_ok);
    DF_FREE(q.out_sum);
    DF_FREE(q.out_cnt);
    return col;
}

static bool df__window_group_one(void *col, const void *src, df_window_op op,
                                 bool pick, bool exact, const size_t *rows,
                                 size_t lo, size_t hi)
{
    double acc = 0.0, x;
    int64_t iacc = 0, v = 0;
    size_t count = 0;

    for (size_t i = lo; i < hi; i++) {
        size_t r = rows[i];
        if (!df__window_value(src, r, &x))
            continue;
        if (exact) {
            if (!df__col_val_i64(src, r, &v)) {
                df__set_error("df_window: integer overflow");
                return false;
            }
            if (!count || (op == DF_WIN_GROUP_MIN ? v < iacc : v > iacc))
                iacc = v;
        } else if (!pick) {
            acc += x;
        } else if (!count || (op == DF_WIN_GROUP_MIN ? x < acc : x > acc)) {
            acc = x;
        }
        count++;
    }
    if (!count)
        return true;                              /* the rows stay null */
    if (op == DF_WIN_GROUP_MEAN)
        acc /= (double)count;

    for (size_t i = lo; i < hi; i++) {
        if (exact)
            df__window_set_int(col, rows[i], iacc);
        else
            df__window_set(col, rows[i], &acc);
    }
    return true;
}

/* The sum, mean, minimum or maximum of the whole group, on each of its rows. */
static void *df__window_group(const void *src, df_window_op op, const df__groups *g, size_t n)
{
    bool pick = op == DF_WIN_GROUP_MIN || op == DF_WIN_GROUP_MAX;
    bool exact = pick && df__col_is_int(src);
    void *col = exact ? df__window_int_col(src, n, true)
                      : df__window_col(n, sizeof(double), DF_T_DOUBLE, true);
    if (!col)
        return NULL;

    for (size_t gr = 0; gr < g->ngroups; gr++) {
        if (!df__window_group_one(col, src, op, pick, exact, g->rows,
                                  g->start[gr], g->start[gr + 1])) {
            df__col_free(col);
            return NULL;
        }
    }
    return col;
}

static void df__window_rank_group(void *col, const void *src, df_order order,
                                  const size_t *idx, size_t len)
{
    const df_col_hdr *h = df__hdr(src);
    int64_t rank = 0;

    for (size_t i = 0; i < len; i++) {
        if (df_is_null(src, idx[i]))
            continue;                       /* nulls sort last and get no rank */
        if (h->is_flt && df__col_val_f64(src, idx[i]) != df__col_val_f64(src, idx[i]))
            continue;                       /* NaN sorts after numbers and gets no rank */
        if (i == 0 || df__cmp_elem(src, idx[i - 1], idx[i], order) != 0)
            rank = (int64_t)i + 1;
        df__window_set(col, idx[i], &rank);
    }
}

/* 1 for the first value of the group in sorted order; equal values share a rank. */
static void *df__window_rank(const void *src, df_order order, const df__groups *g, size_t n)
{
    void *col = df__window_col(n, sizeof(int64_t), df__type((int64_t)0), false);
    size_t *idx = (size_t *)DF_MALLOC((n ? n : 1) * sizeof(size_t));
    size_t *tmp = (size_t *)DF_MALLOC((n ? n : 1) * sizeof(size_t));
    const df_col_hdr *h = df__hdr(src);
    bool number = !h->own_ptrs && h->type != DF_T_OTHER && df__is_int_size(h->elem_size);
    uint64_t *keys = number ? (uint64_t *)DF_MALLOC((n ? n : 1) * sizeof(uint64_t)) : NULL;
    if (!col || !idx || !tmp || (number && !keys)) {
        df__col_free(col);
        col = NULL;
    }

    for (size_t gr = 0; col && gr < g->ngroups; gr++) {
        size_t len = g->start[gr + 1] - g->start[gr];
        memcpy(idx, g->rows + g->start[gr], len * sizeof(size_t));
        /* The radix sort is much faster, but not for a handful of rows. */
        if (number && len > DF__WIN_RADIX_MIN)
            df__radix_idx(src, len, order, idx, tmp, keys);
        else
            df__mergesort_idx(src, len, order, idx, tmp);

        df__window_rank_group(col, src, order, idx, len);
    }

    DF_FREE(idx);
    DF_FREE(tmp);
    DF_FREE(keys);
    return col;
}

static void *df__window_number(const df__groups *g, size_t n)
{
    void *col = df__window_col(n, sizeof(int64_t), df__type((int64_t)0), false);
    for (size_t gr = 0; col && gr < g->ngroups; gr++) {
        for (size_t i = g->start[gr]; i < g->start[gr + 1]; i++) {
            int64_t number = (int64_t)(i - g->start[gr]) + 1;
            df__window_set(col, g->rows[i], &number);
        }
    }
    return col;
}

/* The value `back` rows earlier in the group, or later if back is false. */
static void *df__window_shift(const void *src, size_t k, bool back, const df__groups *g, size_t n)
{
    size_t *from = (size_t *)DF_MALLOC((n ? n : 1) * sizeof(size_t));
    if (!from)
        return NULL;

    for (size_t gr = 0; gr < g->ngroups; gr++) {
        size_t lo = g->start[gr], hi = g->start[gr + 1];
        for (size_t i = lo; i < hi; i++) {
            bool there = back ? i - lo >= k : hi - 1 - i >= k;
            from[g->rows[i]] = there ? g->rows[back ? i - k : i + k] : SIZE_MAX;
        }
    }

    void *col = df__gather_col(src, from, n, NULL);
    DF_FREE(from);
    return col;
}

DF_API bool df_window(df_t *df, const char *name, df_window_spec spec, const char *const *by)
{
    if (!df || !name) {
        df__set_error("df_window: needs a dataframe and a name");
        df__fail(df);
        return false;
    }

    const void *src = NULL;
    if (spec.op != DF_WIN_ROW_NUMBER) {
        size_t at = df__agg_find_col(df, spec.col);
        if (at == SIZE_MAX) {
            df__set_error("df_window: no column '%s'", spec.col ? spec.col : "(null)");
            df__fail(df);
            return false;
        }
        src = df->cols[at];
    }

    bool grouped = spec.op >= DF_WIN_GROUP_SUM;
    bool needs_number = spec.op <= DF_WIN_MAX || spec.op == DF_WIN_ROLLING_SUM
                     || spec.op == DF_WIN_ROLLING_MEAN || grouped;
    bool adds = spec.op == DF_WIN_SUM || spec.op == DF_WIN_ROLLING_SUM
             || spec.op == DF_WIN_ROLLING_MEAN || spec.op == DF_WIN_GROUP_SUM
             || spec.op == DF_WIN_GROUP_MEAN;
    if ((unsigned)spec.op > DF_WIN_GROUP_MAX
        || (needs_number && !df__col_is_num(src))
        || (adds && df__hdr(src)->time_kind)
        || ((spec.op == DF_WIN_ROLLING_SUM || spec.op == DF_WIN_ROLLING_MEAN) && spec.n == 0)) {
        df__set_error("df_window: this function cannot use column '%s' like that",
                      spec.col ? spec.col : "");
        df__fail(df);
        return false;
    }

    df__clear_error();
    size_t n = df_nrows(df);
    df__groups g = {0};
    void *col = NULL;

    if (df__groups_make(df, by, &g)) {
        switch (spec.op) {
        case DF_WIN_SUM:
        case DF_WIN_MIN:
        case DF_WIN_MAX:
            col = df__window_running(src, spec.op, &g, n);
            break;
        case DF_WIN_ROLLING_SUM:
        case DF_WIN_ROLLING_MEAN:
            col = df__window_rolling(src, spec.op, spec.n, &g, n);
            break;
        case DF_WIN_GROUP_SUM:
        case DF_WIN_GROUP_MEAN:
        case DF_WIN_GROUP_MIN:
        case DF_WIN_GROUP_MAX:
            col = df__window_group(src, spec.op, &g, n);
            break;
        case DF_WIN_RANK:
            col = df__window_rank(src, spec.order, &g, n);
            break;
        case DF_WIN_ROW_NUMBER:
            col = df__window_number(&g, n);
            break;
        case DF_WIN_LAG:
        case DF_WIN_LEAD:
            col = df__window_shift(src, spec.n, spec.op == DF_WIN_LAG, &g, n);
            break;
        }
    }
    df__groups_free(&g);

    if (!col) {
        if (!df_error()[0])
            df__set_error("df_window: out of memory");
        df__fail(df);
        return false;
    }

    /* df_add checks the name; the new column is freed if it is refused. */
    if (!df__add_col(df, name, col, df__hdr(col)->elem_size, df__hdr(col)->type)) {
        df__col_free(col);
        return false;
    }
    return true;
}
