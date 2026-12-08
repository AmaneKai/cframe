#include "df_api.h"
#include "df_internal.h"
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>

/* The input of a reader: a memory buffer, or a file read one chunk at a time.
 * A reader can also ask for bytes at an offset, as Parquet does. */
#define DF__CHUNK 65536

/* long is 32 bits on Windows, so use the 64-bit calls there. */
#if defined(_MSC_VER)
#  define DF__FSEEK(fp, off, whence) _fseeki64((fp), (__int64)(off), (whence))
#  define DF__FTELL(fp)              ((long long)_ftelli64(fp))
#  define DF__OFF_MAX                LLONG_MAX
#else
#  define DF__FSEEK(fp, off, whence) fseek((fp), (long)(off), (whence))
#  define DF__FTELL(fp)              ((long long)ftell(fp))
#  define DF__OFF_MAX                LONG_MAX
#endif

typedef struct {
    FILE       *fp;
    char       *chunk;
    const char *mem;
    size_t      mem_len;
    const char *p;
    const char *end;
} df__src;

/* Open a regular file. mem_name is the function to suggest for a pipe. */
DF__PRIV bool df__src_open(df__src *s, const char *path, const char *mem_name)
{
    memset(s, 0, sizeof(*s));
    if (!path) {
        df__set_error("no path");
        return false;
    }

    s->fp = fopen(path, "rb");
    if (!s->fp) {
        df__set_error("cannot open '%s': %s", path, strerror(errno));
        return false;
    }
    if (fseek(s->fp, 0, SEEK_SET) != 0) {
        df__set_error("'%s' is not a regular file; use %s", path, mem_name);
        fclose(s->fp);
        s->fp = NULL;
        return false;
    }

    s->chunk = (char *)DF_MALLOC(DF__CHUNK);
    if (!s->chunk) {
        df__set_error("out of memory");
        fclose(s->fp);
        s->fp = NULL;
        return false;
    }
    s->p = s->end = s->chunk;
    return true;
}

DF__PRIV void df__src_mem(df__src *s, const void *buf, size_t len)
{
    memset(s, 0, sizeof(*s));
    s->mem = (const char *)buf;
    s->mem_len = len;
    s->p = s->mem;
    s->end = s->mem + len;
}

DF__PRIV void df__src_close(df__src *s)
{
    if (s->fp)
        fclose(s->fp);
    DF_FREE(s->chunk);
    memset(s, 0, sizeof(*s));
}

DF__PRIV bool df__src_fill(df__src *s)
{
    if (s->p < s->end)
        return true;
    if (!s->fp)
        return false;

    size_t got = fread(s->chunk, 1, DF__CHUNK, s->fp);
    s->p = s->chunk;
    s->end = s->chunk + got;

    return got > 0;
}

DF__PRIV int df__peek(df__src *s)
{
    return df__src_fill(s) ? (unsigned char)*s->p : EOF;
}

DF__PRIV bool df__src_rewind(df__src *s)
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

/* The size of the whole input, or false if it is unknown. */
DF__PRIV bool df__src_size(df__src *s, uint64_t *out)
{
    if (!s->fp) {
        *out = s->mem_len;
        return true;
    }
    if (DF__FSEEK(s->fp, 0, SEEK_END) != 0)
        return false;

    long long n = DF__FTELL(s->fp);
    if (n < 0)
        return false;

    *out = (uint64_t)n;
    s->p = s->end = s->chunk;    /* the chunk is no longer at the read position */
    return true;
}

/* Copy n bytes at offset off. False if they are not all there. */
DF__PRIV bool df__src_read_at(df__src *s, uint64_t off, size_t n, void *out)
{
    if (!s->fp) {
        if (off > s->mem_len || n > s->mem_len - off)
            return false;
        memcpy(out, s->mem + off, n);
        return true;
    }

    s->p = s->end = s->chunk;
    return off <= (uint64_t)DF__OFF_MAX && DF__FSEEK(s->fp, off, SEEK_SET) == 0
        && fread(out, 1, n, s->fp) == n;
}

/* Read a file of any supported format. Parquet starts with "PAR1". */
DF_API df_t *df_read(const char *path)
{
    df__src s;
    if (!df__src_open(&s, path, "df_read_csv_mem"))
        return NULL;

    char magic[4] = {0};
    bool parquet = df__src_read_at(&s, 0, 4, magic) && memcmp(magic, "PAR1", 4) == 0;
    df__src_close(&s);

    return parquet ? df_read_parquet(path) : df_read_csv(path);
}
