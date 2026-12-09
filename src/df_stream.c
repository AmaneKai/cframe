#include "df_api.h"
#include "df_internal.h"
#include <string.h>

/*
 * Reading a file in parts, and keeping only the rows that pass conditions.
 *
 * - df_keep_where filters a dataframe by a list of conditions.
 * - df_chunks_* hand out a file part by part, so it need not fit in memory.
 * - The "where" option of the readers filters each part before it is kept, and
 *   skips a Parquet block whose smallest and largest values rule it out.
 */

/* ==================== Conditions ==================== */

static size_t df__count_conds(const df_cond *where)
{
    size_t n = 0;
    while (where && where[n].col)
        n++;
    return n;
}

static bool df__compare(df_cmp cmp, int order)
{
    switch (cmp) {
    case DF_EQ: return order == 0;
    case DF_NE: return order != 0;
    case DF_LT: return order < 0;
    case DF_LE: return order <= 0;
    case DF_GT: return order > 0;
    case DF_GE: return order >= 0;
    }
    return false;
}

/* What a condition on a column of this kind must be made with. */
static const char *df__cond_need(bool text, uint8_t time_kind)
{
    return text ? "text (df_when_text)"
         : time_kind == 1 ? "date (df_when_date)"
         : time_kind == 2 ? "datetime (df_when_datetime)" : "number (df_when)";
}

/* Keep the rows that pass all conditions, or at least one if any is true. */
static bool df__keep_matching(df_t *df, const df_cond *where, bool any)
{
    if (!df) {
        df__set_error("%s: no dataframe", any ? "df_keep_any" : "df_keep_where");
        return false;
    }

    size_t nconds = df__count_conds(where), nrows = df_nrows(df);
    uint8_t *pass = (uint8_t *)DF_MALLOC(nrows ? nrows : 1);
    if (!pass) {
        df__set_error("out of memory");
        df__fail(df);
        return false;
    }
    memset(pass, !any, nrows);

    bool ok = true;
    for (size_t k = 0; ok && k < nconds; k++) {
        const df_cond *c = &where[k];
        size_t at = df__agg_find_col(df, c->col);
        const void *col = at == SIZE_MAX ? NULL : df->cols[at];
        bool text = col && df__hdr(col)->own_ptrs;

        if (!col) {
            df__set_error("where: no column '%s' (it must be one that is loaded)", c->col);
            ok = false;
        } else if (text != (c->text != NULL) || (!text && !df__col_is_num(col))
                   || c->kind != df__hdr(col)->time_kind || (unsigned)c->cmp > DF_GE) {
            df__set_error("where: column '%s' needs a %s condition", c->col,
                          df__cond_need(text, df__hdr(col)->time_kind));
            ok = false;
        }

        for (size_t r = 0; ok && r < nrows; r++) {
            if (pass[r] == (uint8_t)any)
                continue;                       /* already decided */
            if (df_is_null(col, r)) {
                pass[r] = 0;                    /* a null passes no condition */
            } else if (text) {
                int order = strcmp(((const char *const *)col)[r], c->text);
                pass[r] = df__compare(c->cmp, (order > 0) - (order < 0));
            } else if (c->kind) {                   /* exact, as whole numbers */
                int64_t v = df__load_i64((const char *)col + r * df__hdr(col)->elem_size,
                                         df__hdr(col)->elem_size);
                pass[r] = df__compare(c->cmp, (v > c->when) - (v < c->when));
            } else {
                double v = df__col_val_f64(col, r);
                pass[r] = v == v && c->value == c->value
                       && df__compare(c->cmp, (v > c->value) - (v < c->value));
            }
        }
    }

    size_t *keep = ok ? (size_t *)DF_MALLOC((nrows ? nrows : 1) * sizeof(size_t)) : NULL;
    if (ok && !keep) {
        df__set_error("out of memory");
        ok = false;
    }
    if (ok) {
        size_t n = 0;
        for (size_t r = 0; r < nrows; r++) {
            if (pass[r])
                keep[n++] = r;
        }
        if (n < nrows)
            df__keep_rows(df, keep, n);
    } else {
        df__fail(df);
    }

    DF_FREE(keep);
    DF_FREE(pass);
    return ok;
}

DF_API bool df__keep_where(df_t *df, const df_cond *where)
{
    return df__keep_matching(df, where, false);
}

DF_API bool df__keep_any(df_t *df, const df_cond *where)
{
    return df__keep_matching(df, where, true);
}

/* True if no row of the block can pass: lo and hi bound its values. */
static bool df__block_ruled_out(const df_cond *c, double lo, double hi)
{
    if (c->value != c->value)
        return true;
    switch (c->cmp) {
    case DF_EQ: return c->value < lo || c->value > hi;
    case DF_LT: return lo >= c->value;
    case DF_LE: return lo > c->value;
    case DF_GT: return hi <= c->value;
    case DF_GE: return hi < c->value;
    case DF_NE: break;
    }
    return false;
}

/* ==================== Parts of a file ==================== */

enum {
    DF__CHUNK_DEFAULT_ROWS = 65536,
};

struct df_chunks {
    bool          parquet;
    bool          failed;
    bool          done;
    df__src       src;
    size_t        left;           /* rows still allowed by max_rows */
    df_cond      *where;          /* our own copy */
    size_t        nconds;

    /* CSV */
    df_csv_opts   o;
    char        **na;             /* our own copy of na_values */
    df__csv_buf   cell;
    char        **headers;
    df__csv_pass  pass;
    size_t        chunk_rows;
    size_t        rows_before;    /* for error messages */

    /* Parquet */
    df__pq_file   pq;
    size_t        group;
    size_t        skipped;        /* blocks that the conditions ruled out */
};

static bool df__copy_conds(struct df_chunks *it, const df_cond *where)
{
    size_t n = df__count_conds(where);
    if (!n)
        return true;

    it->where = (df_cond *)DF_CALLOC(n + 1, sizeof(df_cond));
    if (!it->where)
        return false;

    for (; it->nconds < n; it->nconds++) {
        df_cond *to = &it->where[it->nconds];
        *to = where[it->nconds];
        to->col = df__strdup(to->col);
        to->text = to->text ? df__strdup(to->text) : NULL;
        if (!to->col || (where[it->nconds].text && !to->text)) {
            it->nconds++;
            return false;
        }
    }
    return true;
}

DF_API void df_chunks_close(df_chunks *it)
{
    if (!it)
        return;

    for (size_t k = 0; k < it->nconds; k++) {
        DF_FREE((char *)it->where[k].col);
        DF_FREE((char *)it->where[k].text);
    }
    DF_FREE(it->where);

    for (size_t i = 0; it->na && it->na[i]; i++)
        DF_FREE(it->na[i]);
    DF_FREE(it->na);

    for (size_t c = 0; it->pass.plan && c < it->pass.ncols; c++) {
        df__pool_free(&it->pass.plan[c].pool);
        df__col_free(it->pass.plan[c].col);
    }
    DF_FREE(it->pass.plan);
    df_col_free(it->headers);
    DF_FREE(it->cell.data);

    if (it->parquet)
        df__pq_file_free(&it->pq);
    df__src_close(&it->src);
    DF_FREE(it);
}

static bool df__chunks_types_row(df__csv_pass *p, const char **why)
{
    size_t c = 0;
    bool eol = false;
    do {
        df__csv_col *pc = c < p->ncols ? &p->plan[c] : NULL;
        bool look = pc && pc->use && !pc->forced && pc->kind != DF_CSV_STRING;
        bool quoted = false;
        if (!df__csv_next(p->s, p->cell, p->o, look || !pc, &quoted, &eol, why))
            return false;
        if (!pc && (p->cell->len || quoted)) {
            *why = "more fields than the header";
            return false;
        }
        if (look) {
            bool is_qnull = quoted && p->o->infer_quoted && pc->kind == DF_CSV_AUTO
                         && df__csv_is_null_with(p->cell->data, p->cell->len,
                                                 false, p->o->na_values);
            if (is_qnull)
                pc->quoted_null = true;
            pc->kind = df__csv_kind_after(p, pc->kind, quoted);
            if (pc->kind == DF_CSV_STRING && pc->quoted_null)
                pc->quoted_null = false;
        }
        c++;
    } while (!eol);
    return true;
}

/* Read every row once to find the column types, keeping no values. Each part
 * then has the same types as a read of the whole file. */
static bool df__chunks_types(df_chunks *it)
{
    df__csv_pass *p = &it->pass;
    const char *why = NULL;
    size_t row = 0;

    bool known = true;
    for (size_t c = 0; c < p->ncols; c++)
        known = known && (!p->plan[c].use || p->plan[c].forced);
    if (known)
        return true;               /* every type is given: nothing to find out */

    while ((!it->o.max_rows || row < it->o.max_rows) && df__peek(p->s) != EOF) {
        int first = df__peek(p->s);
        if (p->ncols > 1 && (first == '\r' || first == '\n')) {
            p->s->p++;
            continue;
        }
        if (!df__chunks_types_row(p, &why)) {
            if (why)
                df__set_error("CSV data row %zu: %s", row + 1, why);
            else
                df__set_error("CSV: out of memory");
            return false;
        }
        row++;
    }

    for (size_t c = 0; c < p->ncols; c++) {
        if (p->plan[c].kind == DF_CSV_AUTO)
            p->plan[c].kind = DF_CSV_STRING;
        p->plan[c].forced = true;
    }
    return true;
}

static bool df__chunks_find_col(const df_chunks *it, const char *name,
                                bool *text, uint8_t *kind)
{
    if (it->parquet) {
        for (size_t i = 0; i < it->pq.nfields; i++) {
            const df__pq_col *pc = &it->pq.cols[i];
            if (!pc->use || strcmp(pc->name, name) != 0)
                continue;
            *text = pc->target == DF__PT_STR;
            *kind = pc->target == DF__PT_DATE ? 1
                  : pc->target == DF__PT_TS || pc->target == DF__PT_INT96 ? 2 : 0;
            return true;
        }
        return false;
    }

    for (size_t i = 0; i < it->pass.ncols; i++) {
        if (!it->pass.plan[i].use || !it->headers[i] || strcmp(it->headers[i], name) != 0)
            continue;
        uint8_t ck = it->pass.plan[i].kind;
        *text = ck == DF_CSV_STRING || ck == DF_CSV_AUTO;
        *kind = ck == DF_CSV_DATE ? 1 : ck == DF_CSV_DATETIME ? 2 : 0;
        return true;
    }
    return false;
}

/* Check every "where" condition against the loaded columns and their types. */
static bool df__chunks_check_where(const df_chunks *it)
{
    for (size_t k = 0; k < it->nconds; k++) {
        const df_cond *c = &it->where[k];
        bool text = false;
        uint8_t kind = 0;

        if (!df__chunks_find_col(it, c->col, &text, &kind)) {
            df__set_error("where: no column '%s' (it must be one that is loaded)", c->col);
            return false;
        }
        if (text != (c->text != NULL) || c->kind != kind || (unsigned)c->cmp > DF_GE) {
            df__set_error("where: column '%s' needs a %s condition", c->col,
                          df__cond_need(text, kind));
            return false;
        }
    }
    return true;
}

/* it->src is open. Frees the iterator and returns NULL on failure. */
static df_chunks *df__chunks_csv_start(df_chunks *it, df_csv_opts o, size_t rows)
{
    if (!o.delim)
        o.delim = ',';
    if (o.delim == '"' || o.delim == '\n' || o.delim == '\r') {
        df__set_error("CSV: delim cannot be a quote or a line break");
        goto fail;
    }

    /* The caller's lists may not outlive this call: copy what is used later. */
    size_t nna = df__count_names(o.na_values);
    if (o.na_values) {
        it->na = (char **)DF_CALLOC(nna + 1, sizeof(char *));
        if (!it->na)
            goto oom;
        for (size_t i = 0; i < nna; i++) {
            it->na[i] = df__strdup(o.na_values[i]);
            if (!it->na[i])
                goto oom;
        }
        o.na_values = (const char *const *)it->na;
    }
    if (!df__copy_conds(it, o.where))
        goto oom;
    o.where = NULL;

    it->o = o;
    it->chunk_rows = rows ? rows : DF__CHUNK_DEFAULT_ROWS;
    it->left = o.max_rows ? o.max_rows : SIZE_MAX;
    it->pass.s = &it->src;
    it->pass.cell = &it->cell;
    it->pass.o = &it->o;

    if (!df__csv_preamble(&it->src, &it->o))
        goto fail;
    it->headers = df__csv_read_header(&it->src, &it->cell, &it->o);
    if (!it->headers)
        goto fail;

    it->pass.headers = it->headers;
    it->pass.ncols = df_len(it->headers);
    it->pass.plan = (df__csv_col *)DF_CALLOC(it->pass.ncols, sizeof(df__csv_col));
    if (!it->pass.plan)
        goto oom;

    /* usecols and types are only read here. */
    if (!df__csv_plan(it->pass.plan, it->headers, it->pass.ncols, &it->o))
        goto fail;
    it->o.usecols = NULL;
    it->o.types = NULL;

    if (!df__chunks_types(it) || !df__chunks_check_where(it)
        || !df__csv_restart(&it->src, &it->cell, &it->o))
        goto fail;
    return it;

oom:
    df__set_error("out of memory");
fail:
    df_chunks_close(it);
    return NULL;
}

/* The next rows of the file as they are, or NULL at the end or on failure. */
static df_t *df__chunks_csv_rows(df_chunks *it)
{
    df__csv_pass *p = &it->pass;
    size_t limit = it->chunk_rows < it->left ? it->chunk_rows : it->left;
    size_t nrows = 0, nout = 0;
    void **cols = (void **)DF_CALLOC(p->ncols, sizeof(void *));
    df_t *df = NULL;
    if (!cols)
        goto oom;

    for (size_t c = 0; c < p->ncols; c++) {
        df__csv_col *pc = &p->plan[c];
        if (pc->use && !df__csv_alloc_col(pc, p->headers[c], limit))
            goto oom;
    }

    p->cap = limit;
    p->base = it->rows_before;
    if (!df__csv_rows(p, limit, &nrows)) {
        it->failed = true;
        goto done;
    }
    if (it->src.fp && ferror(it->src.fp)) {
        df__set_error("CSV: read error");
        it->failed = true;
        goto done;
    }
    if (nrows == 0) {
        it->done = true;
        goto done;
    }

    for (size_t c = 0; c < p->ncols; c++) {
        if (p->plan[c].use) {
            cols[nout++] = p->plan[c].col;
            p->plan[c].col = NULL;
        }
    }
    df = df__from_cols(cols, nout);   /* frees the columns on failure */
    if (!df)
        it->failed = true;
    it->rows_before += nrows;
    if (it->left != SIZE_MAX)
        it->left -= nrows;
    goto done;

oom:
    df__set_error("out of memory");
    it->failed = true;
done:
    for (size_t c = 0; p->plan && c < p->ncols; c++) {
        df__pool_free(&p->plan[c].pool);
        df__col_free(p->plan[c].col);
        p->plan[c].col = NULL;
    }
    DF_FREE(cols);
    return df;
}

static bool df__pq_col_ruled_out(const df__pq_file *f, const df__pq_group *g, const df_cond *c)
{
    for (size_t i = 0; i < f->nfields; i++) {
        const df__pq_col *pc = &f->cols[i];
        if (!pc->use || strcmp(pc->name, c->col) != 0)
            continue;
        double lo, hi;
        return df__pq_bounds(pc, &g->chunks[pc->leaf], &lo, &hi)
            && df__block_ruled_out(c, lo, hi);
    }
    return false;
}

/* Can any row of this block pass? Uses the smallest and largest value that the
 * file records for each column. */
static bool df__pq_block_may_pass(df_chunks *it, const df__pq_group *g)
{
    for (size_t k = 0; k < it->nconds; k++) {
        const df_cond *c = &it->where[k];
        if (c->text)
            continue;
        if (c->value != c->value)
            return false;
        /* A double is exact up to 2^53: no skipping for a time beyond that. */
        if (c->kind && (c->value >= 9007199254740992.0 || c->value <= -9007199254740992.0))
            continue;
        if (df__pq_col_ruled_out(&it->pq, g, c))
            return false;
    }
    return true;
}

/* The next block of a Parquet file. */
static df_t *df__chunks_pq_rows(df_chunks *it)
{
    df__pq_file *f = &it->pq;

    for (; it->group < f->m.ngroups && it->left; it->group++) {
        const df__pq_group *g = &f->m.groups[it->group];
        if (g->nrows < 0 || g->nchunks != f->nleaves) {
            df__set_error("Parquet: row group %zu does not match the schema", it->group);
            it->failed = true;
            return NULL;
        }
        if (g->nrows == 0)
            continue;
        if (!df__pq_block_may_pass(it, g)) {
            it->skipped++;
            if (it->left != SIZE_MAX)
                it->left = (uint64_t)g->nrows >= it->left ? 0 : it->left - (size_t)g->nrows;
            continue;
        }

        f->first_group = it->group;
        f->ngroups = it->group + 1;
        f->nrows = (uint64_t)g->nrows;
        f->o.max_rows = it->left == SIZE_MAX ? 0 : it->left;
        df_t *df = NULL;
        if (df__pq_alloc_cols(f) && df__pq_load(f))
            df = df__pq_table(f);

        for (size_t i = 0; i < f->nfields; i++) {
            df__pool_free(&f->cols[i].pool);
            df__col_free(f->cols[i].col);
            f->cols[i].col = NULL;
        }
        if (!df) {
            it->failed = true;
            return NULL;
        }
        if (it->left != SIZE_MAX)
            it->left -= df_nrows(df);
        it->group++;
        return df;
    }

    it->done = true;
    return NULL;
}

DF_API df_t *df_chunks_next(df_chunks *it)
{
    while (it && !it->done && !it->failed && it->left) {
        df_t *df = it->parquet ? df__chunks_pq_rows(it) : df__chunks_csv_rows(it);
        if (!df)
            return NULL;

        if (it->nconds && !df__keep_where(df, it->where)) {
            df_free(df);
            it->failed = true;
            return NULL;
        }
        if (df_nrows(df))
            return df;
        df_free(df);              /* no row passed: go on to the next part */
    }
    return NULL;
}

DF_API bool df_chunks_ok(const df_chunks *it)
{
    return it && !it->failed;
}

DF_API size_t df_chunks_skipped(const df_chunks *it)
{
    return it ? it->skipped : 0;
}

static df_chunks *df__chunks_new(void)
{
    df_chunks *it = (df_chunks *)DF_CALLOC(1, sizeof(df_chunks));
    if (!it)
        df__set_error("out of memory");
    return it;
}

DF_API df_chunks *df_chunks_csv(const char *path, df_csv_opts opts, size_t rows)
{
    df_chunks *it = df__chunks_new();
    if (!it)
        return NULL;
    if (!df__src_open(&it->src, path, "a regular file")) {
        DF_FREE(it);
        return NULL;
    }
    return df__chunks_csv_start(it, opts, rows);
}

/* it->src is set. Frees the iterator and returns NULL on failure. */
static df_chunks *df__chunks_pq_start(df_chunks *it, df_parquet_opts o)
{
    it->parquet = true;
    it->left = o.max_rows ? o.max_rows : SIZE_MAX;
    it->pq.s = &it->src;
    it->pq.o = o;

    if (!df__copy_conds(it, o.where)) {
        df__set_error("out of memory");
        df_chunks_close(it);
        return NULL;
    }
    if (!df__pq_open_footer(&it->pq) || !df__pq_schema(&it->pq) || !df__pq_select(&it->pq)
        || !df__pq_check_types(&it->pq) || !df__chunks_check_where(it)) {
        df_chunks_close(it);
        return NULL;
    }
    it->pq.o.usecols = NULL;      /* used above only */
    it->pq.o.where = NULL;
    return it;
}

DF_API df_chunks *df_chunks_parquet(const char *path, df_parquet_opts opts)
{
    df_chunks *it = df__chunks_new();
    if (!it)
        return NULL;
    if (!df__src_open(&it->src, path, "a regular file")) {
        DF_FREE(it);
        return NULL;
    }
    return df__chunks_pq_start(it, opts);
}

/* Add the file's columns to df, with no rows. */
static bool df__chunks_empty(df_chunks *it, df_t *df)
{
    size_t n = it->parquet ? it->pq.nfields : it->pass.ncols;

    if (it->parquet) {
        it->pq.nrows = 0;
        if (!df__pq_alloc_cols(&it->pq))
            return false;
    }

    for (size_t i = 0; i < n; i++) {
        bool use = it->parquet ? it->pq.cols[i].use : it->pass.plan[i].use;
        if (!use)
            continue;
        if (!it->parquet && !df__csv_alloc_col(&it->pass.plan[i], it->headers[i], 0)) {
            df__set_error("out of memory");
            return false;
        }

        void **slot = it->parquet ? &it->pq.cols[i].col : &it->pass.plan[i].col;
        const df_col_hdr *h = df__hdr(*slot);
        if (!df__add_col(df, h->name, *slot, h->elem_size, h->type))
            return false;
        *slot = NULL;                 /* df owns it now */
    }
    return true;
}

/* Take every part and put them together. Closes the iterator. */
static df_t *df__chunks_collect(df_chunks *it)
{
    if (!it)
        return NULL;

    df_t *all = df_new();
    df_t *part;
    while (all && (part = df_chunks_next(it))) {
        if (!df_append(all, part)) {
            df_free(all);
            all = NULL;
        }
        df_free(part);
    }
    if (!df_chunks_ok(it)) {
        df_free(all);
        all = NULL;
    }

    /* No row passed: return the columns with no rows. */
    if (all && all->ncols == 0 && !df__chunks_empty(it, all)) {
        df_free(all);
        all = NULL;
    }

    df_chunks_close(it);
    return all;
}

/* The readers use these when "where" is set. They take over the open source. */
static df_t *df__csv_read_where(df__src *s, df_csv_opts o)
{
    df_chunks *it = df__chunks_new();
    if (!it)
        return NULL;

    it->src = *s;
    memset(s, 0, sizeof(*s));
    return df__chunks_collect(df__chunks_csv_start(it, o, DF__CHUNK_DEFAULT_ROWS));
}

static df_t *df__pq_read_where(df__src *s, df_parquet_opts o)
{
    df_chunks *it = df__chunks_new();
    if (!it)
        return NULL;

    it->src = *s;
    memset(s, 0, sizeof(*s));
    return df__chunks_collect(df__chunks_pq_start(it, o));
}
