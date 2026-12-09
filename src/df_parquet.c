#include "df_api.h"
#include "df_internal.h"
#include <stdio.h>
#include <string.h>

/*
 * A Parquet reader for flat tables, without libraries.
 *
 * File: "PAR1", column chunks, a footer in Thrift compact form, its length, "PAR1".
 * Each column chunk holds pages: an optional dictionary page, then data pages.
 * The reader loads one column chunk at a time, so memory stays near the table size.
 */

/* ==================== Thrift compact protocol ==================== */

enum {
    DF__TR_STOP, DF__TR_TRUE, DF__TR_FALSE, DF__TR_BYTE, DF__TR_I16, DF__TR_I32,
    DF__TR_I64, DF__TR_DOUBLE, DF__TR_BINARY, DF__TR_LIST, DF__TR_SET, DF__TR_MAP,
    DF__TR_STRUCT
};

enum {
    DF__PQ_MAX_DEPTH     = 64,
    DF__PQ_BUF_INIT      = 4096,
    DF__PQ_MIN_FILE_SIZE = 12,
    DF__PQ_MAX_WORKERS   = 4,
};

#define DF__PQ_MAX_ROWS (SIZE_MAX / 16)

typedef struct {
    const uint8_t *p;
    const uint8_t *end;
    bool           bad;
    int            depth;
} df__tr;

static uint64_t df__tr_varint(df__tr *t)
{
    uint64_t v = 0;
    for (int shift = 0; shift < 64; shift += 7) {
        if (t->p >= t->end)
            break;
        uint8_t b = *t->p++;
        v |= (uint64_t)(b & 0x7F) << shift;
        if (!(b & 0x80))
            return v;
    }
    t->bad = true;
    return 0;
}

static int64_t df__tr_zigzag(df__tr *t)
{
    uint64_t v = df__tr_varint(t);
    return (int64_t)((v >> 1) ^ -(v & 1));
}

/* Read a field header. False at the end of the struct or on bad input. */
static bool df__tr_field(df__tr *t, int *last, int *type, int *id)
{
    if (t->bad || t->p >= t->end) {
        t->bad = true;
        return false;
    }

    uint8_t b = *t->p++;
    if (b == 0)
        return false;

    *type = b & 15;
    int delta = b >> 4;
    *id = delta ? *last + delta : (int)(int16_t)df__tr_zigzag(t);
    *last = *id;
    return !t->bad;
}

static void df__tr_list(df__tr *t, int *elem_type, size_t *n)
{
    *elem_type = 0;
    *n = 0;
    if (t->p >= t->end) {
        t->bad = true;
        return;
    }

    uint8_t b = *t->p++;
    uint64_t size = b >> 4;
    if (size == 15)
        size = df__tr_varint(t);

    /* Each element takes at least one byte, so a larger size is a lie. */
    if (t->bad || size > (uint64_t)(t->end - t->p)) {
        t->bad = true;
        return;
    }

    *elem_type = b & 15;
    *n = (size_t)size;
}

static void df__tr_skip(df__tr *t, int type)
{
    if (t->bad)
        return;
    if (++t->depth > DF__PQ_MAX_DEPTH) {
        t->bad = true;
        return;
    }

    switch (type) {
    case DF__TR_TRUE:
    case DF__TR_FALSE:
        break;
    case DF__TR_BYTE:
        if (t->p < t->end) t->p++;
        else t->bad = true;
        break;
    case DF__TR_I16:
    case DF__TR_I32:
    case DF__TR_I64:
        df__tr_varint(t);
        break;
    case DF__TR_DOUBLE:
        if (t->end - t->p < 8) t->bad = true;
        else t->p += 8;
        break;
    case DF__TR_BINARY: {
        uint64_t n = df__tr_varint(t);
        if (t->bad || n > (uint64_t)(t->end - t->p)) t->bad = true;
        else t->p += n;
        break;
    }
    case DF__TR_LIST:
    case DF__TR_SET: {
        int et;
        size_t n;
        df__tr_list(t, &et, &n);
        for (size_t i = 0; i < n && !t->bad; i++) {
            if (et == DF__TR_TRUE || et == DF__TR_FALSE)
                df__tr_skip(t, DF__TR_BYTE);   /* a bool element is one byte */
            else
                df__tr_skip(t, et);
        }
        break;
    }
    case DF__TR_MAP: {
        uint64_t n = df__tr_varint(t);
        if (n == 0 || t->bad)
            break;
        if (t->p >= t->end) {
            t->bad = true;
            break;
        }
        uint8_t kv = *t->p++;
        if (n > (uint64_t)(t->end - t->p) / 2) {
            t->bad = true;
            break;
        }
        int kt = kv >> 4, vt = kv & 15;
        if (kt == DF__TR_TRUE || kt == DF__TR_FALSE) kt = DF__TR_BYTE;
        if (vt == DF__TR_TRUE || vt == DF__TR_FALSE) vt = DF__TR_BYTE;
        for (uint64_t i = 0; i < n && !t->bad; i++) {
            df__tr_skip(t, kt);
            df__tr_skip(t, vt);
        }
        break;
    }
    case DF__TR_STRUCT: {
        int last = 0, ft, id;
        while (df__tr_field(t, &last, &ft, &id))
            df__tr_skip(t, ft);
        break;
    }
    default:
        t->bad = true;
    }

    t->depth--;
}

static int64_t df__tr_int(df__tr *t, int type)
{
    if (type == DF__TR_BYTE) {
        if (t->p >= t->end) {
            t->bad = true;
            return 0;
        }
        return (int8_t)*t->p++;
    }
    if (type == DF__TR_I16 || type == DF__TR_I32 || type == DF__TR_I64)
        return df__tr_zigzag(t);

    df__tr_skip(t, type);
    t->bad = true;
    return 0;
}

static bool df__tr_bool(df__tr *t, int type)
{
    if (type == DF__TR_TRUE || type == DF__TR_FALSE)
        return type == DF__TR_TRUE;

    df__tr_skip(t, type);
    t->bad = true;
    return false;
}

static bool df__tr_binary(df__tr *t, int type, const uint8_t **s, size_t *n)
{
    if (type != DF__TR_BINARY) {
        df__tr_skip(t, type);
        t->bad = true;
        return false;
    }

    uint64_t len = df__tr_varint(t);
    if (t->bad || len > (uint64_t)(t->end - t->p)) {
        t->bad = true;
        return false;
    }

    *s = t->p;
    *n = (size_t)len;
    t->p += len;
    return true;
}

/* ==================== The footer ==================== */

enum { DF__PQ_BOOLEAN, DF__PQ_INT32, DF__PQ_INT64, DF__PQ_INT96, DF__PQ_FLOAT,
       DF__PQ_DOUBLE, DF__PQ_BYTE_ARRAY, DF__PQ_FIXED };

enum { DF__LT_NONE, DF__LT_STRING, DF__LT_DATE, DF__LT_TIMESTAMP, DF__LT_TIME,
       DF__LT_INT, DF__LT_DECIMAL, DF__LT_OTHER };

typedef struct {
    int     type;          /* -1 for a group */
    int64_t type_length;   /* fixed-length bytes */
    int     repetition;    /* 0 required, 1 optional, 2 repeated */
    char   *name;
    int64_t nchildren;
    int     converted;     /* -1 if absent */
    int64_t scale;
    int     logical;
    int     unit;          /* timestamps: 1 ms, 2 us, 3 ns */
    int     bits;          /* integer logical type */
    bool    is_signed;
} df__pq_el;

typedef struct {
    bool    external;
    bool    has_meta;
    int     type;
    int     codec;
    int64_t num_values;
    int64_t comp_size;
    int64_t data_off;
    int64_t dict_off;
    bool    has_dict;
    uint8_t min[8], max[8];      /* the recorded bounds of the values, as stored */
    uint8_t min_len, max_len;
} df__pq_chunk;

typedef struct {
    int64_t       nrows;
    size_t        nchunks;
    df__pq_chunk *chunks;
} df__pq_group;

typedef struct {
    df__pq_el    *els;
    size_t        nels;
    int64_t       nrows;
    df__pq_group *groups;
    size_t        ngroups;
} df__pq_meta;

static void df__pq_unit(df__tr *t, df__pq_el *e)
{
    int last = 0, type, id;
    while (df__tr_field(t, &last, &type, &id)) {
        if (id >= 1 && id <= 3)
            e->unit = id;
        df__tr_skip(t, type);
    }
}

static void df__pq_logical_decimal(df__tr *t, df__pq_el *e)
{
    e->logical = DF__LT_DECIMAL;
    int last = 0, type, id;
    while (df__tr_field(t, &last, &type, &id)) {
        if (id == 1) e->scale = df__tr_int(t, type);
        else df__tr_skip(t, type);
    }
}

static void df__pq_logical_ts(df__tr *t, df__pq_el *e)
{
    e->logical = DF__LT_TIMESTAMP;
    int last = 0, type, id;
    while (df__tr_field(t, &last, &type, &id)) {
        if (id == 2 && type == DF__TR_STRUCT) df__pq_unit(t, e);
        else df__tr_skip(t, type);
    }
}

static void df__pq_logical_int(df__tr *t, df__pq_el *e)
{
    e->logical = DF__LT_INT;
    int last = 0, type, id;
    while (df__tr_field(t, &last, &type, &id)) {
        if (id == 1)      e->bits = (int)df__tr_int(t, type);
        else if (id == 2) e->is_signed = df__tr_bool(t, type);
        else df__tr_skip(t, type);
    }
}

static void df__pq_logical(df__tr *t, df__pq_el *e)
{
    int last = 0, type, id;
    while (df__tr_field(t, &last, &type, &id)) {
        if (type != DF__TR_STRUCT) {
            df__tr_skip(t, type);
            continue;
        }
        if (id == 1 || id == 4 || id == 12) {      /* STRING, ENUM, JSON */
            e->logical = DF__LT_STRING;
            df__tr_skip(t, type);
        } else if (id == 5) {
            df__pq_logical_decimal(t, e);
        } else if (id == 6) {
            e->logical = DF__LT_DATE;
            df__tr_skip(t, type);
        } else if (id == 7) {
            e->logical = DF__LT_TIME;
            df__tr_skip(t, type);
        } else if (id == 8) {
            df__pq_logical_ts(t, e);
        } else if (id == 10) {
            df__pq_logical_int(t, e);
        } else {
            e->logical = DF__LT_OTHER;
            df__tr_skip(t, type);
        }
    }
}

static bool df__pq_read_name(df__tr *t, int type, char **out_name)
{
    const uint8_t *s;
    size_t n;
    if (!df__tr_binary(t, type, &s, &n))
        return true;
    if (memchr(s, 0, n)) {
        t->bad = true;
        return true;
    }
    DF_FREE(*out_name);   /* a damaged file can name a column twice */
    *out_name = (char *)DF_MALLOC(n + 1);
    if (!*out_name)
        return false;
    memcpy(*out_name, s, n);
    (*out_name)[n] = '\0';
    return true;
}

static bool df__pq_element(df__tr *t, df__pq_el *e)
{
    *e = (df__pq_el){ .type = -1, .converted = -1 };
    int last = 0, type, id;

    while (df__tr_field(t, &last, &type, &id)) {
        if (id == 1)      e->type = (int)df__tr_int(t, type);
        else if (id == 2) e->type_length = df__tr_int(t, type);
        else if (id == 3) e->repetition = (int)df__tr_int(t, type);
        else if (id == 4 && !df__pq_read_name(t, type, &e->name)) return false;
        else if (id == 4) continue;
        else if (id == 5) e->nchildren = df__tr_int(t, type);
        else if (id == 6) e->converted = (int)df__tr_int(t, type);
        else if (id == 7) e->scale = df__tr_int(t, type);
        else if (id == 10 && type == DF__TR_STRUCT) df__pq_logical(t, e);
        else df__tr_skip(t, type);
    }
    return true;
}

/* Statistics: fields 5 and 6 are max_value and min_value. */
static void df__pq_statistics(df__tr *t, df__pq_chunk *c)
{
    int last = 0, type, id;
    while (df__tr_field(t, &last, &type, &id)) {
        const uint8_t *s;
        size_t n;
        if ((id == 5 || id == 6) && type == DF__TR_BINARY) {
            if (df__tr_binary(t, type, &s, &n) && (n == 4 || n == 8)) {
                memcpy(id == 5 ? c->max : c->min, s, n);
                if (id == 5) c->max_len = (uint8_t)n;
                else         c->min_len = (uint8_t)n;
            }
        } else {
            df__tr_skip(t, type);
        }
    }
}

static void df__pq_col_meta(df__tr *t, df__pq_chunk *c)
{
    int last = 0, type, id;
    c->has_meta = true;
    while (df__tr_field(t, &last, &type, &id)) {
        switch (id) {
        case 1:  c->type = (int)df__tr_int(t, type); break;
        case 4:  c->codec = (int)df__tr_int(t, type); break;
        case 5:  c->num_values = df__tr_int(t, type); break;
        case 7:  c->comp_size = df__tr_int(t, type); break;
        case 9:  c->data_off = df__tr_int(t, type); break;
        case 11: c->dict_off = df__tr_int(t, type); c->has_dict = true; break;
        case 12:
            if (type == DF__TR_STRUCT) df__pq_statistics(t, c);
            else df__tr_skip(t, type);
            break;
        default: df__tr_skip(t, type);
        }
    }
}

static void df__pq_chunk_entry(df__tr *t, df__pq_chunk *chunk)
{
    int last = 0, type, id;
    while (df__tr_field(t, &last, &type, &id)) {
        if (id == 1) {
            chunk->external = true;
            df__tr_skip(t, type);
        } else if (id == 3 && type == DF__TR_STRUCT) {
            df__pq_col_meta(t, chunk);
        } else {
            df__tr_skip(t, type);
        }
    }
}

static bool df__pq_chunks_list(df__tr *t, df__pq_group *g)
{
    int et;
    df__tr_list(t, &et, &g->nchunks);
    if (t->bad || (g->nchunks && et != DF__TR_STRUCT)) {
        g->nchunks = 0;
        t->bad = true;
        return true;
    }
    size_t alloc_n = g->nchunks ? g->nchunks : 1;
    g->chunks = (df__pq_chunk *)DF_CALLOC(alloc_n, sizeof(df__pq_chunk));
    if (!g->chunks)
        return false;

    for (size_t i = 0; i < g->nchunks && !t->bad; i++)
        df__pq_chunk_entry(t, &g->chunks[i]);
    return true;
}

static bool df__pq_group_parse(df__tr *t, df__pq_group *g)
{
    int last = 0, type, id;
    while (df__tr_field(t, &last, &type, &id)) {
        if (id == 3) {
            g->nrows = df__tr_int(t, type);
        } else if (id == 1 && type == DF__TR_LIST && !g->chunks) {
            if (!df__pq_chunks_list(t, g))
                return false;
        } else {
            df__tr_skip(t, type);
        }
    }
    return true;
}

static void df__pq_meta_free(df__pq_meta *m)
{
    for (size_t i = 0; m->els && i < m->nels; i++)
        DF_FREE(m->els[i].name);
    for (size_t i = 0; m->groups && i < m->ngroups; i++)
        DF_FREE(m->groups[i].chunks);
    DF_FREE(m->els);
    DF_FREE(m->groups);
}

static bool df__pq_parse_els(df__tr *t, df__pq_meta *m)
{
    int et;
    df__tr_list(t, &et, &m->nels);
    if (t->bad || (m->nels && et != DF__TR_STRUCT)) {
        m->nels = 0;
        t->bad = true;
        return true;
    }
    size_t alloc_n = m->nels ? m->nels : 1;
    m->els = (df__pq_el *)DF_CALLOC(alloc_n, sizeof(df__pq_el));
    if (!m->els)
        return false;
    for (size_t i = 0; i < m->nels && !t->bad; i++) {
        if (!df__pq_element(t, &m->els[i]))
            return false;
    }
    return true;
}

static bool df__pq_parse_groups(df__tr *t, df__pq_meta *m)
{
    int et;
    df__tr_list(t, &et, &m->ngroups);
    if (t->bad || (m->ngroups && et != DF__TR_STRUCT)) {
        m->ngroups = 0;
        t->bad = true;
        return true;
    }
    size_t alloc_n = m->ngroups ? m->ngroups : 1;
    m->groups = (df__pq_group *)DF_CALLOC(alloc_n, sizeof(df__pq_group));
    if (!m->groups)
        return false;
    for (size_t i = 0; i < m->ngroups && !t->bad; i++) {
        if (!df__pq_group_parse(t, &m->groups[i]))
            return false;
    }
    return true;
}

/* False on bad input (t->bad) or when memory runs out. */
static bool df__pq_meta_parse(df__tr *t, df__pq_meta *m)
{
    int last = 0, type, id;
    while (df__tr_field(t, &last, &type, &id)) {
        if (id == 2 && type == DF__TR_LIST && !m->els) {
            if (!df__pq_parse_els(t, m))
                return false;
        } else if (id == 3) {
            m->nrows = df__tr_int(t, type);
        } else if (id == 4 && type == DF__TR_LIST && !m->groups) {
            if (!df__pq_parse_groups(t, m))
                return false;
        } else {
            df__tr_skip(t, type);
        }
    }

    if (!m->els || m->nels == 0)
        t->bad = true;
    return true;
}

/* ==================== Columns of the table ==================== */

/* Where a value goes: the CFrames column type. */
enum { DF__PT_BOOL, DF__PT_I8, DF__PT_I16, DF__PT_I32, DF__PT_I64, DF__PT_U8, DF__PT_U16,
       DF__PT_U32, DF__PT_U64, DF__PT_F32, DF__PT_F64, DF__PT_STR, DF__PT_DATE, DF__PT_TS,
       DF__PT_INT96, DF__PT_DEC, DF__PT_DEC_BYTES };

typedef union {
    int64_t i;
    double  f;
    char   *s;
} df__pq_val;

typedef struct {
    const char      *name;
    const df__pq_el *el;
    size_t           leaf;        /* the column chunk index in each row group */
    bool             flat;
    bool             use;
    int              target;
    int              max_def;
    int64_t          ts_div;      /* timestamp units per second */
    double           dec_div;     /* 10^scale */
    void            *col;
    df__pool         pool;
} df__pq_col;

/* The number of leaf columns under element *idx, which moves past the subtree. */
static bool df__pq_subtree(const df__pq_meta *m, size_t *idx, size_t *leaves, int depth)
{
    if (*idx >= m->nels || depth > DF__PQ_MAX_DEPTH)
        return false;

    const df__pq_el *e = &m->els[(*idx)++];
    if (e->nchildren < 0)
        return false;
    if (e->type != -1) {
        if (e->nchildren != 0)
            return false;
        (*leaves)++;
        return true;
    }
    for (int64_t k = 0; k < e->nchildren; k++) {
        if (!df__pq_subtree(m, idx, leaves, depth + 1))
            return false;
    }
    return true;
}

static double df__pq_pow10(int64_t exp)
{
    double res = 1.0, base = 10.0;
    while (exp > 0) {
        if (exp & 1)
            res *= base;
        exp >>= 1;
        if (exp)
            base *= base;
    }
    return res;
}

static const char *df__pq_codec_name(int codec)
{
    static const char *const names[] = { "UNCOMPRESSED", "SNAPPY", "GZIP", "LZO", "BROTLI",
                                         "LZ4", "ZSTD", "LZ4_RAW" };
    return codec >= 0 && codec < 8 ? names[codec] : "an unknown";
}

static const char *df__pq_target_int(df__pq_col *pc)
{
    const df__pq_el *e = pc->el;
    int lt = e->logical, ct = e->converted;
    bool is64 = e->type == DF__PQ_INT64;

    if (lt == DF__LT_TIME || ct == 7 || ct == 8)
        return "it holds a time of day";
    if (lt == DF__LT_DATE || ct == 6) {
        pc->target = DF__PT_DATE;
        return is64 ? "it is a date stored as INT64" : NULL;
    }
    if (lt == DF__LT_DECIMAL || ct == 5) {
        if (e->scale < 0 || e->scale > 308)
            return "its decimal scale is out of range";
        pc->target = DF__PT_DEC;
        pc->dec_div = df__pq_pow10(e->scale);
        return NULL;
    }
    if (is64 && (lt == DF__LT_TIMESTAMP || ct == 9 || ct == 10)) {
        int unit = lt == DF__LT_TIMESTAMP ? e->unit : (ct == 9 ? 1 : 2);
        pc->target = DF__PT_TS;
        pc->ts_div = unit == 1 ? 1000 : unit == 2 ? 1000000 : 1000000000;
        return unit >= 1 && unit <= 3 ? NULL : "its timestamp unit is unknown";
    }

    int bits = is64 ? 64 : 32;
    bool is_signed = true;
    if (lt == DF__LT_INT) {
        bits = e->bits;
        is_signed = e->is_signed;
    } else if (ct >= 11 && ct <= 18) {
        static const int conv_bits[] = { 8, 16, 32, 64, 8, 16, 32, 64 };
        bits = conv_bits[ct - 11];
        is_signed = ct >= 15;
    }

    if (bits == 8)       pc->target = is_signed ? DF__PT_I8  : DF__PT_U8;
    else if (bits == 16) pc->target = is_signed ? DF__PT_I16 : DF__PT_U16;
    else if (bits == 32) pc->target = is_signed ? DF__PT_I32 : DF__PT_U32;
    else if (bits == 64) pc->target = is_signed ? DF__PT_I64 : DF__PT_U64;
    else return "its integer width is unknown";
    return NULL;
}

static const char *df__pq_target_bytes(df__pq_col *pc)
{
    const df__pq_el *e = pc->el;
    if (e->logical == DF__LT_DECIMAL || e->converted == 5) {
        if (e->scale < 0 || e->scale > 308)
            return "its decimal scale is out of range";
        if (e->type == DF__PQ_FIXED && e->type_length <= 0)
            return "its fixed length is invalid";
        pc->target = DF__PT_DEC_BYTES;
        pc->dec_div = df__pq_pow10(e->scale);
        return NULL;
    }
    if (e->type == DF__PQ_FIXED)
        return "it holds fixed-length bytes (such as a UUID or a float16)";
    pc->target = DF__PT_STR;
    return NULL;
}

/* Choose the CFrames type. NULL on success, else the reason the column cannot be read. */
static const char *df__pq_target(df__pq_col *pc)
{
    if (!pc->flat)
        return "it is nested (a list, map or struct)";

    switch (pc->el->type) {
    case DF__PQ_BOOLEAN: pc->target = DF__PT_BOOL;  return NULL;
    case DF__PQ_INT32:
    case DF__PQ_INT64:   return df__pq_target_int(pc);
    case DF__PQ_INT96:   pc->target = DF__PT_INT96; return NULL;
    case DF__PQ_FLOAT:   pc->target = DF__PT_F32;   return NULL;
    case DF__PQ_DOUBLE:  pc->target = DF__PT_F64;   return NULL;
    case DF__PQ_BYTE_ARRAY:
    case DF__PQ_FIXED:   return df__pq_target_bytes(pc);
    default:             return "its type is unknown";
    }
}

static bool df__pq_alloc(df__pq_col *pc, size_t nrows)
{
    static const struct { uint8_t size; uint8_t uns, flt, time; } info[] = {
        [DF__PT_BOOL]  = { 1, 1, 0, 0 }, [DF__PT_I8]    = { 1, 0, 0, 0 },
        [DF__PT_I16]   = { 2, 0, 0, 0 }, [DF__PT_I32]   = { 4, 0, 0, 0 },
        [DF__PT_I64]   = { 8, 0, 0, 0 }, [DF__PT_U8]    = { 1, 1, 0, 0 },
        [DF__PT_U16]   = { 2, 1, 0, 0 }, [DF__PT_U32]   = { 4, 1, 0, 0 },
        [DF__PT_U64]   = { 8, 1, 0, 0 }, [DF__PT_F32]   = { 4, 0, 1, 0 },
        [DF__PT_F64]   = { 8, 0, 1, 0 }, [DF__PT_STR]   = { 8, 0, 0, 0 },
        [DF__PT_DATE]  = { 4, 0, 0, 1 }, [DF__PT_TS]    = { 8, 0, 0, 2 },
        [DF__PT_INT96] = { 8, 0, 0, 2 }, [DF__PT_DEC]   = { 8, 0, 1, 0 },
        [DF__PT_DEC_BYTES] = { 8, 0, 1, 0 },
    };
    static const df_type types[] = {
        [DF__PT_BOOL] = DF_T_BOOL,
        [DF__PT_I8]   = df__type((int8_t)0),   [DF__PT_I16] = df__type((int16_t)0),
        [DF__PT_I32]  = df__type((int32_t)0),  [DF__PT_I64] = df__type((int64_t)0),
        [DF__PT_U8]   = df__type((uint8_t)0),  [DF__PT_U16] = df__type((uint16_t)0),
        [DF__PT_U32]  = df__type((uint32_t)0), [DF__PT_U64] = df__type((uint64_t)0),
        [DF__PT_F32]  = DF_T_FLOAT, [DF__PT_F64] = DF_T_DOUBLE, [DF__PT_STR] = DF_T_STR,
        [DF__PT_DATE] = DF_T_DATE, [DF__PT_TS] = DF_T_DATETIME,
        [DF__PT_INT96] = DF_T_DATETIME, [DF__PT_DEC] = DF_T_DOUBLE,
        [DF__PT_DEC_BYTES] = DF_T_DOUBLE,
    };

    size_t esz = info[pc->target].size;
    if (pc->target == DF__PT_STR)
        esz = sizeof(char *);

    pc->col = df__col_grow(NULL, nrows ? nrows : 1, esz);
    if (!pc->col)
        return false;

    df_col_hdr *h = df__hdr(pc->col);
    h->type = types[pc->target];
    h->is_uns = info[pc->target].uns;
    h->is_flt = info[pc->target].flt;
    h->time_kind = info[pc->target].time;
    h->own_ptrs = pc->target == DF__PT_STR;
    h->name = df__strdup(pc->name);

    return h->name != NULL;
}

/* ==================== Decoding ==================== */

static uint32_t df__le32(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static uint64_t df__le64(const uint8_t *p)
{
    return (uint64_t)df__le32(p) | (uint64_t)df__le32(p + 4) << 32;
}

/* w bits (w <= 64) at bit position pos, lowest bits first. Missing bytes read as 0. */
static uint64_t df__pq_bits(const uint8_t *p, size_t avail, size_t pos, int w)
{
    size_t byte = pos >> 3;
    int off = (int)(pos & 7);

    if (w <= 56 && byte + 8 <= avail) {
        uint64_t x = df__le64(p + byte) >> off;
        return w == 0 ? 0 : x & (~0ULL >> (64 - w));
    }

    uint64_t v = 0;
    for (int got = 0; got < w;) {
        int take = 8 - off;
        if (take > w - got)
            take = w - got;
        uint64_t b = byte < avail ? p[byte] : 0;
        v |= ((b >> off) & ((1ULL << take) - 1)) << got;
        got += take;
        off = 0;
        byte++;
    }
    return v;
}

static bool df__pq_hybrid_packed(df__tr *t, uint64_t groups, int w,
                                 size_t n, size_t *k, uint32_t *out)
{
    if (groups == 0)
        return false;
    size_t rem = n - *k;
    size_t take = groups > rem / 8 ? rem : (size_t)groups * 8;
    if (w == 0) {
        for (size_t i = 0; i < take; i++)
            out[(*k)++] = 0;
        return true;
    }

    size_t avail = (size_t)(t->end - t->p);
    if (groups > avail / (size_t)w)
        return false;
    size_t bytes = (size_t)groups * (size_t)w;
    for (size_t i = 0; i < take; i++)
        out[(*k)++] = (uint32_t)df__pq_bits(t->p, bytes, i * (size_t)w, w);
    t->p += bytes;
    return true;
}

static bool df__pq_hybrid_rle(df__tr *t, uint64_t count, int w,
                              size_t n, size_t *k, uint32_t *out)
{
    int vb = (w + 7) / 8;
    if (count == 0 || t->end - t->p < vb)
        return false;

    uint32_t v = 0;
    for (int b = 0; b < vb; b++)
        v |= (uint32_t)t->p[b] << (8 * b);
    t->p += vb;

    for (uint64_t i = 0; i < count && *k < n; i++)
        out[(*k)++] = v;
    return true;
}

/* The RLE / bit-packed hybrid encoding, for levels and dictionary indices. */
static bool df__pq_hybrid(const uint8_t *p, const uint8_t *end, int w, size_t n, uint32_t *out)
{
    if (w < 0 || w > 32)
        return false;

    df__tr t = { p, end, false, 0 };
    size_t k = 0;
    while (k < n) {
        uint64_t h = df__tr_varint(&t);
        if (t.bad)
            return false;

        bool ok = (h & 1)
            ? df__pq_hybrid_packed(&t, h >> 1, w, n, &k, out)
            : df__pq_hybrid_rle(&t, h >> 1, w, n, &k, out);
        if (!ok)
            return false;
    }
    return true;
}

static bool df__pq_delta(const uint8_t *p, const uint8_t *end, size_t n, bool is32, df__pq_val *out)
{
    if (n == 0 && p == end)
        return true;

    df__tr t = { p, end, false, 0 };
    uint64_t block = df__tr_varint(&t), minis = df__tr_varint(&t);
    uint64_t total = df__tr_varint(&t);
    uint64_t last = (uint64_t)df__tr_zigzag(&t);
    if (t.bad || minis == 0 || block == 0 || block % minis || (block / minis) % 8
        || block > (1u << 20) || total != n)
        return false;
    if (n == 0)
        return true;

    size_t per_mini = (size_t)(block / minis), k = 0;
    out[k++].i = is32 ? (int32_t)(uint32_t)last : (int64_t)last;

    while (k < n) {
        uint64_t min_delta = (uint64_t)df__tr_zigzag(&t);
        if (t.bad || (uint64_t)(t.end - t.p) < minis)
            return false;
        const uint8_t *widths = t.p;
        t.p += minis;

        for (uint64_t m = 0; m < minis && k < n; m++) {
            int w = widths[m];
            if (w > 64)
                return false;
            size_t bytes = (per_mini / 8) * (size_t)w;
            if (bytes > (size_t)(t.end - t.p))
                return false;
            for (size_t j = 0; j < per_mini && k < n; j++) {
                last += min_delta + df__pq_bits(t.p, bytes, j * (size_t)w, w);
                out[k++].i = is32 ? (int32_t)(uint32_t)last : (int64_t)last;
            }
            t.p += bytes;
        }
    }
    return true;
}

/* A growable scratch buffer that the reader keeps between pages. */
typedef struct {
    uint8_t *data;
    size_t   cap;
} df__pq_buf;

static bool df__pq_reserve(df__pq_buf *b, size_t n)
{
    if (n <= b->cap)
        return true;

    size_t cap = df__grow_cap(b->cap, n, DF__PQ_BUF_INIT);
    uint8_t *p = (uint8_t *)DF_REALLOC(b->data, cap);
    if (!p)
        return false;

    b->data = p;
    b->cap = cap;
    return true;
}

static bool df__snappy_literal(df__tr *t, uint8_t tag, uint8_t *out, size_t out_n, size_t *o)
{
    uint64_t len = tag >> 2;
    if (len >= 60) {
        int nb = (int)len - 59;
        if (t->end - t->p < nb)
            return false;
        len = 0;
        for (int b = 0; b < nb; b++)
            len |= (uint64_t)t->p[b] << (8 * b);
        t->p += nb;
    }
    len++;
    if (len > (uint64_t)(t->end - t->p) || len > (uint64_t)(out_n - *o))
        return false;

    memcpy(out + *o, t->p, (size_t)len);
    t->p += (size_t)len;
    *o += (size_t)len;
    return true;
}

static bool df__snappy_copy(df__tr *t, uint8_t tag, uint8_t *out, size_t out_n, size_t *o)
{
    size_t len, off;
    if ((tag & 3) == 1) {
        if (t->p >= t->end)
            return false;
        len = ((tag >> 2) & 7) + 4;
        off = (size_t)(tag >> 5) << 8 | *t->p++;
    } else if ((tag & 3) == 2) {
        if (t->end - t->p < 2)
            return false;
        len = (size_t)(tag >> 2) + 1;
        off = (size_t)t->p[0] | (size_t)t->p[1] << 8;
        t->p += 2;
    } else {
        if (t->end - t->p < 4)
            return false;
        len = (size_t)(tag >> 2) + 1;
        off = df__le32(t->p);
        t->p += 4;
    }

    if (off == 0 || off > *o || len > out_n - *o)
        return false;
    if (off >= len) {
        memcpy(out + *o, out + *o - off, len);
    } else {
        for (size_t i = 0; i < len; i++)
            out[*o + i] = out[*o + i - off];
    }
    *o += len;
    return true;
}

static bool df__snappy(const uint8_t *in, size_t n, uint8_t *out, size_t out_n)
{
    df__tr t = { in, in + n, false, 0 };
    if (df__tr_varint(&t) != out_n || t.bad)
        return false;

    size_t o = 0;
    while (t.p < t.end) {
        uint8_t tag = *t.p++;
        bool ok = (tag & 3) == 0
            ? df__snappy_literal(&t, tag, out, out_n, &o)
            : df__snappy_copy(&t, tag, out, out_n, &o);
        if (!ok)
            return false;
    }
    return o == out_n;
}

/* Everything the decoder needs for one column chunk. */
typedef struct {
    df__pq_col *pc;
    int         codec;
    int         ptype;
    size_t      fixed_len;   /* FIXED_LEN_BYTE_ARRAY */
    bool        dec_bytes;   /* bytes hold a big-endian decimal */
    df__pq_buf  page;        /* decompressed bytes */
    df__pq_buf  vals;        /* df__pq_val */
    df__pq_buf  levels;      /* uint32_t */
    df__pq_buf  text;        /* one string with its NUL */
    df__pq_val *dict;
    size_t      dict_n;
    const char *why;
} df__pq_dec;

/* A big-endian two's complement integer of any length, as a double. A negative
 * value is built from its complement: -x is ~x + 1. Subtracting 2^(8n) from the
 * unsigned value would lose every small negative number to rounding. */
static double df__pq_be_number(const uint8_t *p, size_t n)
{
    bool neg = n && (p[0] & 0x80);
    double v = 0.0;
    for (size_t i = 0; i < n; i++)
        v = v * 256.0 + (uint8_t)(neg ? ~p[i] : p[i]);

    return neg ? -v - 1.0 : v;
}

static bool df__pq_has_strings(const df__pq_dec *d)
{
    return d->ptype == DF__PQ_BYTE_ARRAY && !d->dec_bytes;
}

static void df__pq_release(df__pq_dec *d, df__pq_val *v, size_t n)
{
    if (!df__pq_has_strings(d))
        return;
    for (size_t i = 0; i < n; i++)
        df__str_release(v[i].s);
}

static void df__pq_drop_dict(df__pq_dec *d)
{
    if (d->dict)
        df__pq_release(d, d->dict, d->dict_n);
    DF_FREE(d->dict);
    d->dict = NULL;
    d->dict_n = 0;
}

static bool df__pq_plain_num(df__pq_dec *d, const uint8_t *p, size_t avail, size_t n,
                             df__pq_val *out)
{
    static const size_t width[] = { 0, 4, 8, 12, 4, 8, 0, 0 };
    size_t w = width[d->ptype];
    if (n > avail / w) {
        d->why = "a page is shorter than its values";
        return false;
    }

    for (size_t i = 0; i < n; i++, p += w) {
        if (d->ptype == DF__PQ_INT32) {
            out[i].i = (int32_t)df__le32(p);
        } else if (d->ptype == DF__PQ_INT64) {
            out[i].i = (int64_t)df__le64(p);
        } else if (d->ptype == DF__PQ_FLOAT) {
            uint32_t b = df__le32(p);
            float f;
            memcpy(&f, &b, 4);
            out[i].f = f;
        } else if (d->ptype == DF__PQ_DOUBLE) {
            uint64_t b = df__le64(p);
            memcpy(&out[i].f, &b, 8);
        } else {
            /* INT96: nanoseconds of the day, then the Julian day. */
            int64_t nanos = (int64_t)df__le64(p);
            int64_t day = (int64_t)(int32_t)df__le32(p + 8) - 2440588;
            if (nanos < 0 || nanos >= 86400000000000LL || day > 106751990 || day < -106751990) {
                d->why = "a time is out of range";
                return false;
            }
            out[i].i = day * DF__US_DAY + nanos / 1000;
        }
    }
    return true;
}

static bool df__pq_plain_bytes(df__pq_dec *d, const uint8_t *p, const uint8_t *end, size_t n,
                               df__pq_val *out, bool use_pool)
{
    for (size_t i = 0; i < n; i++) {
        if (end - p < 4) {
            df__pq_release(d, out, i);
            d->why = "a page is shorter than its values";
            return false;
        }
        size_t len = df__le32(p);
        p += 4;
        if (len > (size_t)(end - p)) {
            df__pq_release(d, out, i);
            d->why = "a page is shorter than its values";
            return false;
        }
        if (d->dec_bytes) {
            out[i].f = df__pq_be_number(p, len);
            p += len;
            continue;
        }
        if (memchr(p, 0, len)) {
            df__pq_release(d, out, i);
            d->why = "a string holds a NUL byte";
            return false;
        }
        if (!df__pq_reserve(&d->text, len + 1)) {
            df__pq_release(d, out, i);
            return false;
        }
        memcpy(d->text.data, p, len);
        d->text.data[len] = '\0';
        p += len;

        out[i].s = use_pool ? df__pool_get(&d->pc->pool, (const char *)d->text.data)
                            : df__str_new((const char *)d->text.data);
        if (!out[i].s) {
            df__pq_release(d, out, i);
            return false;
        }
    }
    return true;
}

/* Decode n PLAIN values. On failure the strings already made are released. */
static bool df__pq_plain(df__pq_dec *d, const uint8_t *p, const uint8_t *end, size_t n,
                         df__pq_val *out, bool use_pool)
{
    size_t avail = (size_t)(end - p);

    if (d->ptype == DF__PQ_BOOLEAN) {
        if (n / 8 + (n % 8 != 0) > avail) {
            d->why = "a page is shorter than its values";
            return false;
        }
        for (size_t i = 0; i < n; i++)
            out[i].i = (p[i >> 3] >> (i & 7)) & 1;
        return true;
    }

    if (d->ptype == DF__PQ_FIXED) {
        size_t w = d->fixed_len;
        if (w == 0 || n > avail / w) {
            d->why = "a page is shorter than its values";
            return false;
        }
        for (size_t i = 0; i < n; i++, p += w)
            out[i].f = df__pq_be_number(p, w);
        return true;
    }

    if (d->ptype != DF__PQ_BYTE_ARRAY)
        return df__pq_plain_num(d, p, avail, n, out);

    return df__pq_plain_bytes(d, p, end, n, out, use_pool);
}

/* Decode n values in the page's encoding. */
static bool df__pq_values(df__pq_dec *d, int enc, const uint8_t *p, const uint8_t *end,
                          size_t n, df__pq_val *out)
{
    if (enc == 0)                                   /* PLAIN */
        return df__pq_plain(d, p, end, n, out, true);

    if (enc == 2 || enc == 8) {                     /* dictionary indices */
        if (!d->dict) {
            d->why = "a dictionary page is missing";
            return false;
        }
        if (n == 0)
            return true;
        if (p >= end || !df__pq_reserve(&d->levels, n * sizeof(uint32_t))) {
            d->why = p >= end ? "a page is shorter than its values" : NULL;
            return false;
        }
        uint32_t *idx = (uint32_t *)d->levels.data;
        if (!df__pq_hybrid(p + 1, end, p[0], n, idx)) {
            d->why = "bad dictionary indices";
            return false;
        }
        for (size_t i = 0; i < n; i++) {
            if (idx[i] >= d->dict_n) {
                df__pq_release(d, out, i);
                d->why = "a dictionary index is out of range";
                return false;
            }
            out[i] = d->dict[idx[i]];
            if (df__pq_has_strings(d))
                df__str_retain(out[i].s);
        }
        return true;
    }

    if (enc == 3 && d->ptype == DF__PQ_BOOLEAN) {   /* RLE booleans, with a length */
        if (n == 0)
            return true;
        if (end - p < 4) {
            d->why = "bad RLE booleans";
            return false;
        }
        if (!df__pq_reserve(&d->levels, n * sizeof(uint32_t)))
            return false;
        uint32_t *bits = (uint32_t *)d->levels.data;
        size_t len = df__le32(p);
        if (len > (size_t)(end - p - 4) || !df__pq_hybrid(p + 4, p + 4 + len, 1, n, bits)) {
            d->why = "bad RLE booleans";
            return false;
        }
        for (size_t i = 0; i < n; i++)
            out[i].i = bits[i] != 0;
        return true;
    }

    if (enc == 5 && (d->ptype == DF__PQ_INT32 || d->ptype == DF__PQ_INT64)) {
        if (!df__pq_delta(p, end, n, d->ptype == DF__PQ_INT32, out)) {
            d->why = "bad DELTA_BINARY_PACKED values";
            return false;
        }
        return true;
    }

    d->why = "the page uses an encoding that CFrames cannot read";
    return false;
}

/* Bring the page to its uncompressed form. *out may point into src. */
static bool df__pq_inflate(df__pq_dec *d, const uint8_t *src, size_t n, uint64_t full,
                           bool compressed, const uint8_t **out)
{
    if (!compressed || d->codec == 0) {
        *out = src;
        return true;
    }
    if (d->codec != 1) {
        d->why = "compression";
        return false;
    }
    if (full > ((uint64_t)1 << 31)) {
        d->why = "a page is too large";
        return false;
    }
    df__tr st = { src, src + n, false, 0 };
    uint64_t want = df__tr_varint(&st);
    size_t rem = (size_t)(st.end - st.p);
    if (st.bad || want != full || (full == 0 && rem > 0)
        || (full > 0 && (rem < 2 || (rem < full && full > (uint64_t)rem * 22)))) {
        d->why = "bad Snappy data";
        return false;
    }
    if (!df__pq_reserve(&d->page, full ? (size_t)full : 1))
        return false;
    if (!df__snappy(src, n, d->page.data, (size_t)full)) {
        d->why = "bad Snappy data";
        return false;
    }
    *out = d->page.data;
    return true;
}

/* A timestamp in the unit of the file, as microseconds. */
static bool df__pq_to_us(const df__pq_col *pc, int64_t v, int64_t *us)
{
    if (pc->ts_div == 1000) {
        if (v > INT64_MAX / 1000 || v < INT64_MIN / 1000)
            return false;
        *us = v * 1000;
    } else {
        *us = pc->ts_div == 1000000 ? v : df__floor_div(v, 1000);
    }
    return true;
}

/* False if a time does not fit in microseconds. */
static bool df__pq_store(df__pq_col *pc, const df__pq_val *v)
{
    df_col_hdr *h = df__hdr(pc->col);
    char *slot = (char *)pc->col + h->len * h->elem_size;

    switch (pc->target) {
    case DF__PT_BOOL: *(bool *)slot = v->i != 0; break;
    case DF__PT_I8:   *(int8_t *)slot = (int8_t)v->i; break;
    case DF__PT_I16:  *(int16_t *)slot = (int16_t)v->i; break;
    case DF__PT_I32:  *(int32_t *)slot = (int32_t)v->i; break;
    case DF__PT_I64:  *(int64_t *)slot = v->i; break;
    case DF__PT_U8:   *(uint8_t *)slot = (uint8_t)v->i; break;
    case DF__PT_U16:  *(uint16_t *)slot = (uint16_t)v->i; break;
    case DF__PT_U32:  *(uint32_t *)slot = (uint32_t)v->i; break;
    case DF__PT_U64:  *(uint64_t *)slot = (uint64_t)v->i; break;
    case DF__PT_F32:  *(float *)slot = (float)v->f; break;
    case DF__PT_F64:  *(double *)slot = v->f; break;
    case DF__PT_STR:  *(char **)slot = v->s; break;
    case DF__PT_DATE: *(int32_t *)slot = (int32_t)v->i; break;
    case DF__PT_INT96: *(int64_t *)slot = v->i; break;
    case DF__PT_DEC:  *(double *)slot = (double)v->i / pc->dec_div; break;
    case DF__PT_DEC_BYTES: *(double *)slot = v->f / pc->dec_div; break;
    case DF__PT_TS: {   /* microseconds: milliseconds times 1000, nanoseconds divided */
        int64_t us;
        if (!df__pq_to_us(pc, v->i, &us))
            return false;
        *(int64_t *)slot = us;
        break;
    }
    }
    h->len++;
    return true;
}

/* Decode one data page into the column: levels, then values. */
static bool df__pq_data_page(df__pq_dec *d, int enc, size_t n, const uint32_t *defs,
                             const uint8_t *p, const uint8_t *end)
{
    df__pq_col *pc = d->pc;
    size_t present = n;
    if (defs) {
        present = 0;
        for (size_t i = 0; i < n; i++)
            present += defs[i] == (uint32_t)pc->max_def;
    }

    df_col_hdr *h = df__hdr(pc->col);
    if (n > h->cap - h->len) {
        d->why = "a column has more values than rows";
        return false;
    }
    if (!df__pq_reserve(&d->vals, (present ? present : 1) * sizeof(df__pq_val)))
        return false;

    df__pq_val *vals = (df__pq_val *)d->vals.data;
    if (!df__pq_values(d, enc, p, end, present, vals))
        return false;

    size_t k = 0;
    for (size_t i = 0; i < n; i++) {
        if (defs && defs[i] != (uint32_t)pc->max_def) {
            /* The column has room, so the null does not move it. */
            void *next = df__col_push_null(pc->col, h->elem_size);
            if (!next) {
                df__pq_release(d, vals + k, present - k);
                return false;
            }
            pc->col = next;
            h = df__hdr(next);
            continue;
        }
        if (!df__pq_store(pc, &vals[k++])) {
            d->why = "a time is out of range";
            return false;
        }
    }
    return true;
}

/* The fields of a page header that the reader uses. */
typedef struct {
    int     type;            /* 0 data, 2 dictionary, 3 data version 2 */
    int64_t full, comp;      /* the size, uncompressed and as stored */
    int64_t nvals;
    int     enc, def_enc;
    int64_t def_len, rep_len;
    bool    compressed;
} df__pq_page;

/* DataPageHeader (id 5), DictionaryPageHeader (7) or DataPageHeaderV2 (8). */
static void df__pq_page_detail(df__tr *t, int id, df__pq_page *h)
{
    int last = 0, type, field;
    while (df__tr_field(t, &last, &type, &field)) {
        if (field == 1)                  h->nvals = df__tr_int(t, type);
        else if (id != 8 && field == 2)  h->enc = (int)df__tr_int(t, type);
        else if (id == 5 && field == 3)  h->def_enc = (int)df__tr_int(t, type);
        else if (id == 8 && field == 4)  h->enc = (int)df__tr_int(t, type);
        else if (id == 8 && field == 5)  h->def_len = df__tr_int(t, type);
        else if (id == 8 && field == 6)  h->rep_len = df__tr_int(t, type);
        else if (id == 8 && field == 7)  h->compressed = df__tr_bool(t, type);
        else df__tr_skip(t, type);
    }
}

/* Parse a page header and check that its sizes fit in the bytes that are left. */
static bool df__pq_page_header(df__tr *t, df__pq_page *h)
{
    *h = (df__pq_page){ .type = -1, .def_enc = 3, .compressed = true };
    int last = 0, type, id;

    while (df__tr_field(t, &last, &type, &id)) {
        bool detail = id == 5 || id == 7 || id == 8;
        if (detail && type != DF__TR_STRUCT) {
            t->bad = true;
            break;
        }
        if (detail)      df__pq_page_detail(t, id, h);
        else if (id == 1) h->type = (int)df__tr_int(t, type);
        else if (id == 2) h->full = df__tr_int(t, type);
        else if (id == 3) h->comp = df__tr_int(t, type);
        else df__tr_skip(t, type);
    }

    return !t->bad && h->comp >= 0 && h->full >= 0 && h->nvals >= 0 && h->def_len >= 0
        && h->rep_len >= 0 && (uint64_t)h->comp <= (uint64_t)(t->end - t->p);
}

static bool df__pq_dict_page(df__pq_dec *d, const uint8_t *page, const df__pq_page *h)
{
    if (d->dict) {
        d->why = "duplicate dictionary page";
        return false;
    }

    const uint8_t *raw;
    if (!df__pq_inflate(d, page, (size_t)h->comp, (uint64_t)h->full, true, &raw))
        return false;

    size_t raw_n = raw == page ? (size_t)h->comp : (size_t)h->full;
    size_t max_n = 0;
    switch (d->ptype) {
    case DF__PQ_BOOLEAN:
        max_n = raw_n > SIZE_MAX / 8 ? SIZE_MAX : raw_n * 8;
        break;
    case DF__PQ_INT32:
    case DF__PQ_FLOAT:
    case DF__PQ_BYTE_ARRAY:
        max_n = raw_n / 4;
        break;
    case DF__PQ_INT64:
    case DF__PQ_DOUBLE:
        max_n = raw_n / 8;
        break;
    case DF__PQ_INT96:
        max_n = raw_n / 12;
        break;
    case DF__PQ_FIXED:
        max_n = d->fixed_len ? raw_n / d->fixed_len : 0;
        break;
    }
    if ((uint64_t)h->nvals > max_n || (uint64_t)h->nvals > SIZE_MAX / sizeof(df__pq_val)) {
        d->why = "a dictionary page is damaged";
        return false;
    }

    size_t n = (size_t)h->nvals;
    d->dict = (df__pq_val *)DF_MALLOC((n ? n : 1) * sizeof(df__pq_val));
    if (!d->dict)
        return false;

    if (!df__pq_plain(d, raw, raw + raw_n, n, d->dict, false)) {
        DF_FREE(d->dict);
        d->dict = NULL;
        return false;
    }
    d->dict_n = n;
    return true;
}

/* Where the values of a data page are, once the null levels are decoded. */
typedef struct {
    const uint32_t *defs;      /* NULL if the column has no nulls */
    const uint8_t  *vals;
    const uint8_t  *end;
} df__pq_body;

/* Version 1: the whole page is compressed; the levels come first, with a length. */
static bool df__pq_body_v1(df__pq_dec *d, const uint8_t *page, const df__pq_page *h, df__pq_body *b)
{
    if (!df__pq_inflate(d, page, (size_t)h->comp, (uint64_t)h->full, true, &b->vals))
        return false;
    b->end = b->vals + (b->vals == page ? (size_t)h->comp : (size_t)h->full);

    if (d->pc->max_def == 0)
        return true;
    if (h->def_enc != 3 || b->end - b->vals < 4) {
        d->why = "the null flags use an old encoding";
        return false;
    }

    size_t len = df__le32(b->vals);
    if (len > (size_t)(b->end - b->vals - 4)
        || !df__pq_hybrid(b->vals + 4, b->vals + 4 + len, 1, (size_t)h->nvals,
                          (uint32_t *)d->levels.data)) {
        d->why = "bad null flags";
        return false;
    }
    b->defs = (const uint32_t *)d->levels.data;
    b->vals += 4 + len;
    return true;
}

/* Version 2: the levels are never compressed and their lengths are in the header. */
static bool df__pq_body_v2(df__pq_dec *d, const uint8_t *page, const df__pq_page *h, df__pq_body *b)
{
    uint64_t levels = (uint64_t)h->def_len + (uint64_t)h->rep_len;
    if (levels > (uint64_t)h->comp || levels > (uint64_t)h->full) {
        d->why = "a page header is damaged";
        return false;
    }

    const uint8_t *def = page + h->rep_len;
    if (d->pc->max_def > 0) {
        uint32_t *levels_out = (uint32_t *)d->levels.data;
        if (!df__pq_hybrid(def, def + h->def_len, 1, (size_t)h->nvals, levels_out)) {
            d->why = "bad null flags";
            return false;
        }
        b->defs = levels_out;
    }

    const uint8_t *body = def + h->def_len;
    size_t stored = (size_t)((uint64_t)h->comp - levels);
    uint64_t full = (uint64_t)h->full - levels;
    if (!df__pq_inflate(d, body, stored, full, h->compressed, &b->vals))
        return false;

    b->end = b->vals + (b->vals == body ? stored : (size_t)full);
    return true;
}

static bool df__pq_values_page(df__pq_dec *d, const uint8_t *page, const df__pq_page *h)
{
    df_col_hdr *ch = df__hdr(d->pc->col);
    if ((uint64_t)h->nvals > ch->cap - ch->len
        || (uint64_t)h->nvals > SIZE_MAX / sizeof(df__pq_val)) {
        d->why = "a data page has too many values";
        return false;
    }
    size_t n = (size_t)h->nvals;
    if (d->pc->max_def > 0 && !df__pq_reserve(&d->levels, (n ? n : 1) * sizeof(uint32_t)))
        return false;

    df__pq_body b = {0};
    if (!(h->type == 0 ? df__pq_body_v1(d, page, h, &b) : df__pq_body_v2(d, page, h, &b)))
        return false;

    /* Dictionary indices and RLE booleans reuse the levels buffer: copy the levels out. */
    uint32_t *own = NULL;
    if (b.defs && (h->enc == 2 || h->enc == 8 || h->enc == 3)) {
        own = (uint32_t *)DF_MALLOC((n ? n : 1) * sizeof(uint32_t));
        if (!own)
            return false;
        memcpy(own, b.defs, n * sizeof(uint32_t));
        b.defs = own;
    }

    bool ok = df__pq_data_page(d, h->enc, n, b.defs, b.vals, b.end);
    DF_FREE(own);
    return ok;
}

/* Read one column chunk: its dictionary page and its data pages. */
static bool df__pq_chunk_read(df__pq_dec *d, const uint8_t *buf, size_t size, int64_t num_values)
{
    size_t pos = 0;
    int64_t seen = 0;

    while (seen < num_values && pos < size) {
        df__tr t = { buf + pos, buf + size, false, 0 };
        df__pq_page h;
        if (!df__pq_page_header(&t, &h)) {
            d->why = "a page header is damaged";
            return false;
        }
        pos = (size_t)(t.p - buf) + (size_t)h.comp;

        if (h.type == 2) {
            if (!df__pq_dict_page(d, t.p, &h))
                return false;
        } else if (h.type == 0 || h.type == 3) {       /* other types are indexes */
            if (h.nvals > num_values - seen) {
                d->why = "a page has more values than its column";
                return false;
            }
            if (!df__pq_values_page(d, t.p, &h))
                return false;
            seen += h.nvals;
        }
    }

    if (seen != num_values) {
        d->why = "a column chunk ends early";
        return false;
    }
    return true;
}

/* ==================== The reader ==================== */

/* The state of one file read. */
typedef struct {
    df__src        *s;
    df_parquet_opts o;
    uint64_t        size;
    uint8_t        *footer;
    df__pq_meta     m;
    df__pq_col     *cols;
    size_t          nfields, nleaves;
    size_t          ngroups;          /* the row groups to read end here */
    size_t          first_group;      /* and start here (reading in parts) */
    uint64_t        nrows;
} df__pq_file;

static bool df__pq_open_footer(df__pq_file *f)
{
    uint8_t tail[8], head[4];
    if (!df__src_size(f->s, &f->size) || f->size < DF__PQ_MIN_FILE_SIZE
        || !df__src_read_at(f->s, 0, 4, head)
        || !df__src_read_at(f->s, f->size - 8, 8, tail)
        || memcmp(head, "PAR1", 4) != 0 || memcmp(tail + 4, "PAR1", 4) != 0) {
        df__set_error("Parquet: not a Parquet file");
        return false;
    }

    uint32_t len = df__le32(tail);
    if (len > f->size - DF__PQ_MIN_FILE_SIZE) {
        df__set_error("Parquet: the footer is damaged");
        return false;
    }
    f->footer = (uint8_t *)DF_MALLOC(len ? len : 1);
    if (!f->footer) {
        df__set_error("out of memory");
        return false;
    }
    if (!df__src_read_at(f->s, f->size - 8 - len, len, f->footer)) {
        df__set_error("Parquet: cannot read the footer");
        return false;
    }

    df__tr t = { f->footer, f->footer + len, false, 0 };
    if (!df__pq_meta_parse(&t, &f->m)) {
        df__set_error("out of memory");
        return false;
    }
    if (t.bad || f->m.nrows < 0) {
        df__set_error("Parquet: the footer is damaged");
        return false;
    }
    return true;
}

/* The top-level fields, and the leaf columns under each. */
static bool df__pq_schema(df__pq_file *f)
{
    const df__pq_meta *m = &f->m;
    if (m->els[0].type != -1 || m->els[0].nchildren < 0
        || (uint64_t)m->els[0].nchildren >= m->nels) {
        df__set_error("Parquet: the schema is damaged");
        return false;
    }
    f->nfields = (size_t)m->els[0].nchildren;

    f->cols = (df__pq_col *)DF_CALLOC(f->nfields ? f->nfields : 1, sizeof(df__pq_col));
    if (!f->cols) {
        df__set_error("out of memory");
        return false;
    }

    size_t idx = 1;
    for (size_t i = 0; i < f->nfields; i++) {
        size_t first = f->nleaves, top = idx;
        if (!df__pq_subtree(m, &idx, &f->nleaves, 0) || !m->els[top].name) {
            df__set_error("Parquet: the schema is damaged");
            return false;
        }
        df__pq_col *pc = &f->cols[i];
        pc->name = m->els[top].name;
        pc->el = &m->els[top];
        pc->leaf = first;
        pc->flat = m->els[top].type != -1 && m->els[top].nchildren == 0
                   && m->els[top].repetition != 2;
        pc->max_def = m->els[top].repetition == 1;
        pc->use = !f->o.usecols;
    }
    if (idx != m->nels) {
        df__set_error("Parquet: the schema is damaged");
        return false;
    }
    return true;
}

static bool df__pq_select(df__pq_file *f)
{
    for (const char *const *u = f->o.usecols; u && *u; u++) {
        size_t found = 0;
        for (size_t i = 0; i < f->nfields; i++) {
            if (strcmp(f->cols[i].name, *u) == 0) {
                f->cols[i].use = true;
                found++;
            }
        }
        if (found != 1) {
            df__set_error(found ? "Parquet: usecols: the file has '%s' more than once"
                                : "Parquet: usecols: no column '%s'", *u);
            return false;
        }
    }
    return true;
}

/* Count the rows of the row groups to read, and give each column its room. */
/* Choose the CFrames type of every used column. */
static bool df__pq_check_types(df__pq_file *f)
{
    for (size_t i = 0; i < f->nfields; i++) {
        if (!f->cols[i].use)
            continue;
        const char *why = df__pq_target(&f->cols[i]);
        if (why) {
            df__set_error("Parquet: column '%s' cannot be read: %s; leave it out with usecols",
                          f->cols[i].name, why);
            return false;
        }
    }
    return true;
}

/* Give each used column room for f->nrows. */
static bool df__pq_alloc_cols(df__pq_file *f)
{
    if (f->nrows > DF__PQ_MAX_ROWS) {
        df__set_error("Parquet: too many rows");
        return false;
    }
    for (size_t i = 0; i < f->nfields; i++) {
        if (f->cols[i].use && !df__pq_alloc(&f->cols[i], (size_t)f->nrows)) {
            df__set_error("out of memory");
            return false;
        }
    }
    return true;
}

static bool df__pq_prepare(df__pq_file *f)
{
    while (f->ngroups < f->m.ngroups && (!f->o.max_rows || f->nrows < f->o.max_rows)) {
        const df__pq_group *g = &f->m.groups[f->ngroups];
        if (g->nrows < 0 || g->nchunks != f->nleaves) {
            df__set_error("Parquet: row group %zu does not match the schema", f->ngroups);
            return false;
        }
        if ((uint64_t)g->nrows > DF__PQ_MAX_ROWS - f->nrows) {
            df__set_error("Parquet: too many rows");
            return false;
        }
        f->nrows += (uint64_t)g->nrows;
        f->ngroups++;
    }

    return df__pq_check_types(f) && df__pq_alloc_cols(f);
}

/* The smallest and largest value of a column chunk, as numbers that compare with
 * the loaded column. False if the file does not record them in a usable form. */
static bool df__pq_bounds(const df__pq_col *pc, const df__pq_chunk *c, double *lo, double *hi)
{
    int type = pc->el->type;
    size_t width = type == DF__PQ_INT32 || type == DF__PQ_FLOAT ? 4
                 : type == DF__PQ_INT64 || type == DF__PQ_DOUBLE ? 8 : 0;
    if (!width || c->min_len != width || c->max_len != width)
        return false;

    double v[2];
    for (int k = 0; k < 2; k++) {
        const uint8_t *p = k ? c->max : c->min;
        int64_t i = width == 4 ? (int64_t)(int32_t)df__le32(p) : (int64_t)df__le64(p);

        if (type == DF__PQ_FLOAT) {
            uint32_t bits = df__le32(p);
            float f;
            memcpy(&f, &bits, 4);
            v[k] = f;
        } else if (type == DF__PQ_DOUBLE) {
            uint64_t bits = df__le64(p);
            memcpy(&v[k], &bits, 8);
        } else if (pc->target == DF__PT_DATE) {
            v[k] = (double)i;
        } else if (pc->target == DF__PT_TS) {
            int64_t us;
            if (!df__pq_to_us(pc, i, &us))
                return false;
            v[k] = (double)us;
        } else if (pc->target == DF__PT_U32) {
            v[k] = (double)df__le32(p);
        } else if (pc->target == DF__PT_U64) {
            v[k] = (double)df__le64(p);
        } else if (pc->target >= DF__PT_I8 && pc->target <= DF__PT_U16) {
            v[k] = (double)i;
        } else {
            return false;                       /* decimals and the like */
        }
    }

    /* A double holds whole numbers exactly up to 2^53: no skipping beyond that. */
    if (pc->target == DF__PT_TS || pc->target == DF__PT_DATE) {
        for (int k = 0; k < 2; k++) {
            if (v[k] >= 9007199254740992.0 || v[k] <= -9007199254740992.0)
                return false;
        }
    }

    *lo = v[0];
    *hi = v[1];
    return v[0] == v[0] && v[1] == v[1];
}

/* Check one column chunk's metadata, load its bytes and decode them. */
/* The buffers that one worker uses to decode. */
typedef struct {
    df__pq_buf chunk;
    df__pq_dec d;
} df__pq_scratch;

static void df__pq_scratch_free(df__pq_scratch *w)
{
    df__pq_drop_dict(&w->d);
    DF_FREE(w->d.page.data);
    DF_FREE(w->d.vals.data);
    DF_FREE(w->d.levels.data);
    DF_FREE(w->d.text.data);
    DF_FREE(w->chunk.data);
}

/* lock, if not NULL, guards the file: workers share one read position. */
static bool df__pq_load_chunk(df__pq_file *f, df__pq_scratch *w, df__mutex *lock,
                              df__pq_col *pc, const df__pq_group *g)
{
    const df__pq_chunk *c = &g->chunks[pc->leaf];
    if (c->external || !c->has_meta || c->type != pc->el->type) {
        df__set_error("Parquet: column '%s': %s", pc->name,
                      c->external ? "its data is in another file" : "its metadata is damaged");
        return false;
    }
    if (c->codec != 0 && c->codec != 1) {
        df__set_error("Parquet: column '%s' uses %s compression; CFrames reads "
                      "uncompressed and Snappy files (polars: write_parquet(..., "
                      "compression=\"snappy\"))", pc->name, df__pq_codec_name(c->codec));
        return false;
    }

    if (c->num_values != g->nrows) {
        df__set_error("Parquet: column '%s': its row count does not match the row group", pc->name);
        return false;
    }

    int64_t start = c->has_dict && c->dict_off > 0 && c->dict_off < c->data_off
                  ? c->dict_off : c->data_off;
    if (start < 0 || c->comp_size < 0 || (uint64_t)start > f->size
        || (uint64_t)c->comp_size > f->size - (uint64_t)start
        || (uint64_t)c->comp_size >= SIZE_MAX) {
        df__set_error("Parquet: column '%s': its offsets are damaged", pc->name);
        return false;
    }
    if (!df__pq_reserve(&w->chunk, (size_t)c->comp_size + 1)) {
        df__set_error("out of memory");
        return false;
    }
    if (lock) DF__MUTEX_LOCK(lock);
    bool got = df__src_read_at(f->s, (uint64_t)start, (size_t)c->comp_size, w->chunk.data);
    if (lock) DF__MUTEX_UNLOCK(lock);
    if (!got) {
        df__set_error("Parquet: cannot read column '%s'", pc->name);
        return false;
    }

    size_t before = df_len(pc->col);
    w->d.pc = pc;
    w->d.codec = c->codec;
    w->d.ptype = c->type;
    w->d.fixed_len = pc->el->type_length > 0 ? (size_t)pc->el->type_length : 0;
    w->d.dec_bytes = pc->target == DF__PT_DEC_BYTES;
    w->d.why = NULL;

    bool ok = df__pq_chunk_read(&w->d, w->chunk.data, (size_t)c->comp_size, c->num_values);
    df__pq_drop_dict(&w->d);
    if (ok && df_len(pc->col) - before != (size_t)g->nrows) {
        ok = false;
        w->d.why = "its row count does not match the row group";
    }
    if (!ok) {
        if (w->d.why)
            df__set_error("Parquet: column '%s': %s", pc->name, w->d.why);
        else
            df__set_error("out of memory");
    }
    return ok;
}

/* Move the columns into a new dataframe. */
static df_t *df__pq_table(df__pq_file *f)
{
    void **out = (void **)DF_CALLOC(f->nfields ? f->nfields : 1, sizeof(void *));
    if (!out) {
        df__set_error("out of memory");
        return NULL;
    }

    size_t n = 0;
    for (size_t i = 0; i < f->nfields; i++) {
        if (f->cols[i].use) {
            out[n++] = f->cols[i].col;
            f->cols[i].col = NULL;
        }
    }

    df_t *df = df__from_cols(out, n);   /* frees the columns on failure; the error is set */
    DF_FREE(out);
    if (df && f->o.max_rows && df_nrows(df) > f->o.max_rows)
        df_head(df, f->o.max_rows);

    return df;
}

static void df__pq_file_free(df__pq_file *f)
{
    for (size_t i = 0; f->cols && i < f->nfields; i++) {
        df__pool_free(&f->cols[i].pool);
        df__col_free(f->cols[i].col);
    }
    DF_FREE(f->cols);
    DF_FREE(f->footer);
    df__pq_meta_free(&f->m);
}

/* All row groups of one column after another, on the caller's thread. */
static bool df__pq_load_serial(df__pq_file *f)
{
    df__pq_scratch w;
    memset(&w, 0, sizeof(w));
    bool ok = true;

    for (size_t g = f->first_group; ok && g < f->ngroups; g++) {
        for (size_t i = 0; ok && i < f->nfields; i++) {
            if (f->cols[i].use)
                ok = df__pq_load_chunk(f, &w, NULL, &f->cols[i], &f->m.groups[g]);
        }
    }

    df__pq_scratch_free(&w);
    return ok;
}

/* One task reads one column. Each worker has its own buffers. */
typedef struct {
    df__pq_file    *f;
    size_t         *fields;      /* the columns to read */
    df__pq_scratch *scratch;     /* one for each worker */
    char          (*errors)[200];/* one for each task; empty if it worked */
    df__mutex       lock;
} df__pq_jobs;

static void df__pq_column_task(void *ctx, size_t task, size_t worker)
{
    df__pq_jobs *j = (df__pq_jobs *)ctx;
    df__pq_col *pc = &j->f->cols[j->fields[task]];

    for (size_t g = j->f->first_group; g < j->f->ngroups; g++) {
        if (!df__pq_load_chunk(j->f, &j->scratch[worker], &j->lock, pc, &j->f->m.groups[g])) {
            snprintf(j->errors[task], sizeof(j->errors[task]), "%s", df_error());
            return;
        }
    }
}

static bool df__pq_load(df__pq_file *f)
{
    size_t ncols = 0;
    for (size_t i = 0; i < f->nfields; i++)
        ncols += f->cols[i].use;

    /* Each worker holds a column chunk and its decoded values. Past four, reading
     * gets no faster, and the memory keeps growing. */
    size_t workers = (size_t)df_threads();
    if (workers > DF__PQ_MAX_WORKERS) workers = DF__PQ_MAX_WORKERS;
    if (workers > ncols) workers = ncols;
    if (workers < 2 || f->nrows < DF_PARALLEL_MIN_ROWS)
        return df__pq_load_serial(f);

    df__pq_jobs j;
    memset(&j, 0, sizeof(j));
    j.f = f;
    j.fields = (size_t *)DF_MALLOC(ncols * sizeof(size_t));
    j.scratch = (df__pq_scratch *)DF_CALLOC(workers, sizeof(df__pq_scratch));
    j.errors = (char (*)[200])DF_CALLOC(ncols, sizeof(*j.errors));

    bool ok = j.fields && j.scratch && j.errors;
    if (!ok) {
        df__set_error("out of memory");
    } else {
        size_t n = 0;
        for (size_t i = 0; i < f->nfields; i++) {
            if (f->cols[i].use)
                j.fields[n++] = i;
        }

        DF__MUTEX_INIT(&j.lock);
        df__parallel(ncols, workers, df__pq_column_task, &j);
        DF__MUTEX_FREE(&j.lock);

        for (size_t t = 0; ok && t < ncols; t++) {
            if (j.errors[t][0]) {
                df__set_error("%s", j.errors[t]);    /* the first column that failed */
                ok = false;
            }
        }
    }

    for (size_t i = 0; j.scratch && i < workers; i++)
        df__pq_scratch_free(&j.scratch[i]);
    DF_FREE(j.scratch);
    DF_FREE(j.fields);
    DF_FREE(j.errors);
    return ok;
}

static df_t *df__pq_read_where(df__src *s, df_parquet_opts o);

static df_t *df__pq_read(df__src *s, df_parquet_opts o)
{
    if (o.where && o.where[0].col)
        return df__pq_read_where(s, o);

    df__pq_file f = { .s = s, .o = o };
    df_t *df = NULL;

    if (df__pq_open_footer(&f) && df__pq_schema(&f) && df__pq_select(&f) && df__pq_prepare(&f)
        && df__pq_load(&f))
        df = df__pq_table(&f);

    df__pq_file_free(&f);
    return df;
}

DF_API df_t *df__read_parquet_opts(const char *path, df_parquet_opts opts)
{
    df__src s;
    if (!df__src_open(&s, path, "df_read_parquet_mem"))
        return NULL;

    df_t *df = df__pq_read(&s, opts);
    df__src_close(&s);

    return df;
}

DF_API df_t *df_read_parquet(const char *path)
{
    return df__read_parquet_opts(path, (df_parquet_opts){0});
}

DF_API df_t *df_read_parquet_mem(const void *buf, size_t len, df_parquet_opts opts)
{
    if (!buf) {
        df__set_error("Parquet: no input");
        return NULL;
    }

    df__src s;
    df__src_mem(&s, buf, len);
    return df__pq_read(&s, opts);
}
