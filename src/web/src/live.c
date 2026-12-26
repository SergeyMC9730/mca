// Distributed under the Boost Software License, Version 1.0 (see LICENSE.txt).
#define _XOPEN_SOURCE 700
/* Live tailing and atomic appends for an MCA archive. */
#include <mcoc/live.h>
#include <mcoc/mcoc.h>
#include <fightable/string.h>
#include <cJSON.h>

#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <inttypes.h>
#include <limits.h>
#include <pthread.h>
#include <stdint.h>
#include <stdarg.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#define LIVE_BATCH_MAX 100
#define LIVE_RING_CAP 1024
#define LIVE_OUTPUT_MAX 200
#define LIVE_READ_LIMIT (256 * 1024)

struct live_appended {
    uint64_t offset, length;
    int year, month, day;
};

static pthread_rwlock_t archive_lock = PTHREAD_RWLOCK_INITIALIZER;
void _mcaArchiveReadLock(void) { pthread_rwlock_rdlock(&archive_lock); }
void _mcaArchiveReadUnlock(void) { pthread_rwlock_unlock(&archive_lock); }

static void set_err(char *err, size_t cap, const char *text) {
    if (err && cap) snprintf(err, cap, "%s", text);
}

static int write_all(int fd, const void *data, size_t size) {
    const unsigned char *p = data;
    while (size) {
        ssize_t n = write(fd, p, size);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) return -1;
        p += n;
        size -= (size_t)n;
    }
    return 0;
}

static int pathf(char *dst, size_t cap, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(dst, cap, fmt, ap);
    va_end(ap);
    return n >= 0 && (size_t)n < cap ? 0 : -1;
}

static int mkdir_one(const char *path) {
    if (mkdir(path, 0755) == 0) return 1;
    if (errno == EEXIST) {
        struct stat st;
        if (stat(path, &st) == 0 && S_ISDIR(st.st_mode)) return 0;
    }
    return -1;
}

/* Returns number of levels created, or -1. */
static int mkdir_parents(const char *path, char *created, size_t ncreated) {
    char tmp[PATH_MAX];
    if (strlen(path) >= sizeof(tmp)) return -1;
    strcpy(tmp, path);
    int count = 0;
    for (char *p = tmp + 1; *p; ++p) {
        if (*p != '/') continue;
        *p = '\0';
        int r = mkdir_one(tmp);
        if (r < 0) return -1;
        if (r > 0 && (size_t)count < ncreated) created[count] = 1;
        else if ((size_t)count < ncreated) created[count] = 0;
        count++;
        *p = '/';
    }
    int r = mkdir_one(tmp);
    if (r < 0) return -1;
    if (r > 0 && (size_t)count < ncreated) created[count] = 1;
    else if ((size_t)count < ncreated) created[count] = 0;
    return count + 1;
}

/* -------- actor_registry.bin image (whole-day replacement) -------- */
struct reg_ref { uint64_t offset, length; };
struct reg_block {
    unsigned char name[128];
    struct reg_ref *refs;
    size_t count, capacity;
};
struct reg_image {
    struct reg_block *blocks;
    size_t count, capacity;
    uint64_t total;
    int exists;
};

static void reg_free(struct reg_image *reg) {
    for (size_t i = 0; i < reg->count; ++i) free(reg->blocks[i].refs);
    free(reg->blocks);
    memset(reg, 0, sizeof(*reg));
}

static int reg_add_block(struct reg_image *reg, const unsigned char name[128], struct reg_block **out) {
    if (reg->count == reg->capacity) {
        size_t cap = reg->capacity ? reg->capacity * 2 : 16;
        struct reg_block *p = realloc(reg->blocks, cap * sizeof(*p));
        if (!p) return -1;
        reg->blocks = p;
        reg->capacity = cap;
    }
    struct reg_block *b = &reg->blocks[reg->count++];
    memset(b, 0, sizeof(*b));
    memcpy(b->name, name, 128);
    *out = b;
    return 0;
}

static int reg_add_ref(struct reg_block *b, struct reg_ref ref) {
    if (b->count == b->capacity) {
        size_t cap = b->capacity ? b->capacity * 2 : 8;
        if (cap > SIZE_MAX / sizeof(struct reg_ref)) return -1;
        struct reg_ref *p = realloc(b->refs, cap * sizeof(*p));
        if (!p) return -1;
        b->refs = p;
        b->capacity = cap;
    }
    b->refs[b->count++] = ref;
    return 0;
}

static int read_native_u32(FILE *fp, uint32_t *out) { return fread(out, sizeof(*out), 1, fp) == 1; }
static int write_native_u32(FILE *fp, uint32_t v) { return fwrite(&v, sizeof(v), 1, fp) == 1; }

static int reg_read_file(const char *path, unsigned word_bytes, uint64_t listing_limit,
                         struct reg_image *reg, char *err, size_t errcap) {
    memset(reg, 0, sizeof(*reg));
    struct stat st;
    if (stat(path, &st) != 0) {
        if (errno == ENOENT) return 0;
        set_err(err, errcap, "cannot stat actor_registry.bin");
        return -1;
    }
    if (!S_ISREG(st.st_mode) || st.st_size < 0) {
        set_err(err, errcap, "actor_registry.bin is not a regular file");
        return -1;
    }
    reg->exists = 1;
    FILE *fp = fopen(path, "rb");
    if (!fp) { set_err(err, errcap, "cannot open actor_registry.bin"); return -1; }
    uint64_t size = (uint64_t)st.st_size, pos = 0;
    const uint64_t stride = 2u * word_bytes;
    int rc = -1;
    while (pos < size) {
        unsigned char name[128];
        uint32_t count;
        if (size - pos < 128 + 4 || fseeko(fp, (off_t)pos, SEEK_SET)) goto bad;
        if (fread(name, 1, 128, fp) != 128 || !memchr(name, 0, 128) || !read_native_u32(fp, &count)) goto bad;
        pos += 132;
        if (pos > size || count > (size - pos) / stride) goto bad;
        struct reg_block *block;
        if (reg_add_block(reg, name, &block)) goto oom;
        if (count) {
            block->refs = calloc(count, sizeof(*block->refs));
            if (!block->refs) goto oom;
            block->capacity = count;
            block->count = count;
        }
        for (uint32_t i = 0; i < count; ++i) {
            struct reg_ref ref;
            if (word_bytes == 4) {
                uint32_t v[2];
                if (fread(v, sizeof(v), 1, fp) != 1) goto bad;
                ref.offset = v[0]; ref.length = v[1];
            } else {
                uint64_t v[2];
                if (fread(v, sizeof(v), 1, fp) != 1) goto bad;
                ref.offset = v[0]; ref.length = v[1];
            }
            if (!ref.length || ref.offset > listing_limit || ref.length > listing_limit - ref.offset) goto bad;
            block->refs[i] = ref;
        }
        if (UINT64_MAX - reg->total < count) goto bad;
        reg->total += count;
        pos += (uint64_t)count * stride;
    }
    if (pos != size) goto bad;
    rc = 0;
    goto done;
 oom:
    set_err(err, errcap, "out of memory reading actor_registry.bin");
    goto done;
 bad:
    set_err(err, errcap, "actor_registry.bin is corrupt or has a different MCA_REGISTRY_WORD_BYTES width");
 done:
    fclose(fp);
    if (rc) reg_free(reg);
    return rc;
}

static int reg_write_temp(const char *dir, struct reg_image *reg, unsigned word_bytes,
                          mode_t mode, char *tmp_path, size_t tmp_cap, char *err, size_t errcap) {
    if (pathf(tmp_path, tmp_cap, "%s/.actor_registry.bin.XXXXXX", dir)) {
        set_err(err, errcap, "registry path is too long"); return -1;
    }
    int fd = mkstemp(tmp_path);
    if (fd < 0) { set_err(err, errcap, "cannot create registry temporary file"); return -1; }
    FILE *fp = fdopen(fd, "wb");
    if (!fp) { close(fd); unlink(tmp_path); tmp_path[0] = 0; set_err(err, errcap, "cannot write registry temporary file"); return -1; }
    fchmod(fd, mode);
    int rc = 0;
    for (size_t i = 0; i < reg->count && !rc; ++i) {
        struct reg_block *b = &reg->blocks[i];
        if (b->count > UINT32_MAX || fwrite(b->name, 1, 128, fp) != 128 ||
            !write_native_u32(fp, (uint32_t)b->count)) rc = -1;
        for (size_t j = 0; j < b->count && !rc; ++j) {
            if (word_bytes == 4) {
                uint32_t v[2];
                if (b->refs[j].offset > UINT32_MAX || b->refs[j].length > UINT32_MAX) rc = -1;
                else { v[0] = (uint32_t)b->refs[j].offset; v[1] = (uint32_t)b->refs[j].length; rc = fwrite(v, sizeof(v), 1, fp) == 1 ? 0 : -1; }
            } else {
                uint64_t v[2] = { b->refs[j].offset, b->refs[j].length };
                rc = fwrite(v, sizeof(v), 1, fp) == 1 ? 0 : -1;
            }
        }
    }
    if (fflush(fp) != 0 || fsync(fd) != 0) rc = -1;
    if (fclose(fp) != 0) rc = -1;
    if (rc) { unlink(tmp_path); tmp_path[0] = 0; set_err(err, errcap, "failed to write actor_registry.bin"); }
    return rc;
}

static int write_meta_temp(const char *meta_path, const char *dir, const struct mco_chatlog_entry *entries,
                           size_t n, uint64_t fallback_total, char *tmp_path, size_t tmp_cap,
                           char *err, size_t errcap) {
    cJSON *meta = NULL;
    struct stat st;
    int have_file = stat(meta_path, &st) == 0;
    if (have_file) {
        if (!S_ISREG(st.st_mode)) { set_err(err, errcap, "meta.json is not a regular file"); return -1; }
        FILE *fp = fopen(meta_path, "rb");
        if (!fp || st.st_size < 0 || st.st_size > 16 * 1024 * 1024) { if (fp) fclose(fp); set_err(err, errcap, "cannot read meta.json"); return -1; }
        char *raw = malloc((size_t)st.st_size + 1);
        if (!raw) { fclose(fp); set_err(err, errcap, "out of memory"); return -1; }
        size_t got = fread(raw, 1, (size_t)st.st_size, fp);
        fclose(fp);
        raw[got] = 0;
        meta = cJSON_Parse(raw);
        free(raw);
        if (!meta || !cJSON_IsObject(meta)) {
            cJSON_Delete(meta); set_err(err, errcap, "meta.json is invalid"); return -1;
        }
    } else {
        meta = cJSON_CreateObject();
        if (!meta) { set_err(err, errcap, "out of memory"); return -1; }
    }
    int rc = -1;
    cJSON *messages = cJSON_GetObjectItemCaseSensitive(meta, "messages");
    double old_count = fallback_total;
    if (messages) {
        if (!cJSON_IsNumber(messages)) { set_err(err, errcap, "meta.json messages is invalid"); cJSON_Delete(meta); return -1; }
        old_count = messages->valuedouble;
    } else {
        messages = cJSON_AddNumberToObject(meta, "messages", old_count);
    }
    cJSON *players = cJSON_GetObjectItemCaseSensitive(meta, "players");
    if (players && !cJSON_IsArray(players)) { set_err(err, errcap, "meta.json players is invalid"); cJSON_Delete(meta); return -1; }
    if (!players) players = cJSON_AddArrayToObject(meta, "players");
    if (!messages || !players) { set_err(err, errcap, "out of memory"); cJSON_Delete(meta); return -1; }
    cJSON_SetNumberValue(messages, (double)(old_count + (double)n));
    for (size_t i = 0; i < n; ++i) {
        const char *sender = entries[i].sender;
        int found = 0;
        cJSON *el;
        cJSON_ArrayForEach(el, players) {
            if (cJSON_IsString(el)) {
                const char *s = cJSON_GetStringValue(el);
                if (s && !strcmp(s, sender)) { found = 1; break; }
            }
        }
        if (!found) {
            cJSON *item = cJSON_CreateString(sender);
            if (!item || !cJSON_AddItemToArray(players, item)) { cJSON_Delete(item); set_err(err, errcap, "out of memory"); cJSON_Delete(meta); return -1; }
        }
    }
    char *text = cJSON_PrintUnformatted(meta);
    cJSON_Delete(meta);
    if (!text) { set_err(err, errcap, "cannot serialize meta.json"); return -1; }
    if (pathf(tmp_path, tmp_cap, "%s/.meta.json.XXXXXX", dir)) { cJSON_free(text); set_err(err, errcap, "meta path is too long"); return -1; }
    int fd = mkstemp(tmp_path);
    if (fd < 0) { cJSON_free(text); tmp_path[0] = 0; set_err(err, errcap, "cannot create meta temporary file"); return -1; }
    fchmod(fd, have_file ? (st.st_mode & 07777) : 0644);
    if (write_all(fd, text, strlen(text)) != 0 || fsync(fd) != 0) {
        close(fd); unlink(tmp_path); tmp_path[0] = 0; cJSON_free(text);
        set_err(err, errcap, "failed to write meta.json"); return -1;
    }
    cJSON_free(text);
    if (close(fd) != 0) { unlink(tmp_path); tmp_path[0] = 0; set_err(err, errcap, "failed to close meta.json"); return -1; }
    rc = 0;
    return rc;
}

static int format_line(char *line, size_t cap, const struct mco_chatlog_entry *e, size_t *len) {
    char kind = e->type == MESSAGE_TYPE_SERVER_EVENT ? 'E' :
                e->type == MESSAGE_TYPE_STANDARD ? 'S' : 0;
    if (!kind) return -1;
    int n = snprintf(line, cap, "%c %s %" PRIdMAX " %s\n", kind, e->sender,
                     (intmax_t)e->timestamp, e->content);
    if (n < 0 || (size_t)n >= cap) return -1;
    *len = (size_t)n;
    return 0;
}
static int line_capacity(const struct mco_chatlog_entry *e) {
    return (int)(strlen(e->sender) + strlen(e->content) + 64);
}

static void rollback_listing(const char *listpath, off_t old_size, int existed) {
    int fd = open(listpath, O_RDWR | O_CLOEXEC);
    if (fd >= 0) {
        if (ftruncate(fd, old_size) != 0)
            fprintf(stderr, "realtime: warning: could not roll back listing.txt\n");
        close(fd);
    }
    if (!existed) unlink(listpath);
}

static int append_group(const char *root, const struct mco_chatlog_entry *entries, size_t n,
                        unsigned word_bytes, struct live_appended *out, char *err, size_t errcap) {
    struct tm date;
    time_t stamp = entries[0].timestamp;
    if (!gmtime_r(&stamp, &date)) { set_err(err, errcap, "invalid timestamp"); return -1; }
    for (size_t i = 0; i < n; ++i) {
        struct tm d;
        if (!gmtime_r(&entries[i].timestamp, &d) || d.tm_year != date.tm_year ||
            d.tm_mon != date.tm_mon || d.tm_mday != date.tm_mday) {
            set_err(err, errcap, "mixed dates in append batch"); return -1;
        }
    }
    int yy = date.tm_year - 100, mm = date.tm_mon + 1, dd = date.tm_mday;
    if (yy < 0 || yy > 99 || mm < 1 || mm > 12 || dd < 1 || dd > 31) { set_err(err, errcap, "date outside archive year range"); return -1; }
    char daydir[PATH_MAX], listpath[PATH_MAX], regpath[PATH_MAX], metapath[PATH_MAX];
    if (pathf(daydir, sizeof(daydir), "%s/%02d/%02d/%02d", root, yy, mm, dd) ||
        pathf(listpath, sizeof(listpath), "%s/listing.txt", daydir) ||
        pathf(regpath, sizeof(regpath), "%s/actor_registry.bin", daydir) ||
        pathf(metapath, sizeof(metapath), "%s/meta.json", daydir)) {
        set_err(err, errcap, "archive path is too long"); return -1;
    }
    struct stat lst, rst;
    int listing_existed = stat(listpath, &lst) == 0;
    int reg_existed = stat(regpath, &rst) == 0;
    uint64_t old_size = 0;
    if (listing_existed) {
        if (!S_ISREG(lst.st_mode) || lst.st_size < 0) { set_err(err, errcap, "listing.txt is not a regular file"); return -1; }
        old_size = (uint64_t)lst.st_size;
    }
    /* Never create a partial registry on top of an old CLI-only day. */
    if (old_size > 0 && !reg_existed) {
        set_err(err, errcap, "day uses legacy actors without actor_registry.bin; realtime append unsupported");
        return -1;
    }
    if (!listing_existed && reg_existed) { set_err(err, errcap, "registry exists without listing.txt"); return -1; }

    size_t total = 0;
    for (size_t i = 0; i < n; ++i) total += (size_t)line_capacity(&entries[i]);
    char *newraw = malloc(total + 1);
    if (!newraw) { set_err(err, errcap, "out of memory"); return -1; }

    char created[PATH_MAX] = {0};
    int made_levels = mkdir_parents(daydir, created, sizeof(created));
    if (made_levels < 0) { free(newraw); set_err(err, errcap, "cannot create archive day directory"); return -1; }
    int listing_fd = open(listpath, O_RDWR | O_CREAT | O_CLOEXEC, 0644);
    if (listing_fd < 0) { free(newraw); set_err(err, errcap, "cannot open listing.txt for append"); return -1; }
    struct stat opened;
    if (fstat(listing_fd, &opened) != 0 || !S_ISREG(opened.st_mode) || (uint64_t)opened.st_size != old_size) {
        close(listing_fd); free(newraw); set_err(err, errcap, "listing.txt changed while appending"); return -1;
    }
    if (old_size) {
        unsigned char last;
        if (pread(listing_fd, &last, 1, (off_t)(old_size - 1)) != 1 || last != '\n') {
            close(listing_fd); free(newraw); set_err(err, errcap, "listing.txt does not end in a complete line"); return -1;
        }
    }
    size_t used = 0;
    for (size_t i = 0; i < n; ++i) {
        size_t len = 0;
        if (format_line(newraw + used, total + 1 - used, &entries[i], &len)) {
            close(listing_fd); free(newraw); set_err(err, errcap, "message line is too long"); return -1;
        }
        out[i].offset = old_size + used;
        out[i].length = len;
        out[i].year = yy; out[i].month = mm; out[i].day = dd;
        used += len;
    }
    uint64_t new_size = old_size + used;
    if (new_size > (uint64_t)INT64_MAX - 1 || (word_bytes == 4 && new_size > UINT32_MAX)) {
        close(listing_fd); free(newraw); set_err(err, errcap, "archive listing exceeds supported offset range"); return -1;
    }
    int listing_ok = lseek(listing_fd, (off_t)old_size, SEEK_SET) == (off_t)old_size &&
                     write_all(listing_fd, newraw, used) == 0;
    free(newraw);
    if (!listing_ok || fsync(listing_fd) != 0) {
        if (ftruncate(listing_fd, (off_t)old_size) != 0)
            fprintf(stderr, "realtime: warning: could not roll back listing.txt\n");
        close(listing_fd);
        if (!listing_existed) unlink(listpath);
        set_err(err, errcap, "failed to append listing.txt"); return -1;
    }
    close(listing_fd);

    struct reg_image reg;
    if (reg_read_file(regpath, word_bytes, new_size, &reg, err, errcap)) {
        rollback_listing(listpath, (off_t)old_size, listing_existed);
        return -1;
    }
    uint64_t old_total = reg.total;
    /* Aggregate new refs per sender for this day. */
    for (size_t i = 0; i < n; ++i) {
        const char *sender = entries[i].sender;
        struct reg_block *block = NULL;
        for (size_t b = 0; b < reg.count; ++b) {
            if (!strcasecmp((const char *)reg.blocks[b].name, sender)) { block = &reg.blocks[b]; break; }
        }
        if (!block) {
            unsigned char name[128] = {0};
            size_t sl = strlen(sender);
            for (size_t k = 0; k < sl && k < 127; ++k) name[k] = (unsigned char)tolower((unsigned char)sender[k]);
            if (reg_add_block(&reg, name, &block)) goto reg_oom;
        }
        struct reg_ref ref = { out[i].offset, out[i].length };
        if (reg_add_ref(block, ref)) goto reg_oom;
        reg.total++;
    }

    goto reg_ready;
 reg_oom:
    reg_free(&reg); set_err(err, errcap, "out of memory");
    rollback_listing(listpath, (off_t)old_size, listing_existed);
    return -1;
 reg_ready:
    char regtmp[PATH_MAX] = {0}, metatmp[PATH_MAX] = {0};
    mode_t reg_mode = reg_existed ? (rst.st_mode & 07777) : 0644;
    int reg_ok = reg_write_temp(daydir, &reg, word_bytes, reg_mode, regtmp, sizeof(regtmp), err, errcap);
    reg_free(&reg);
    if (reg_ok) {
        rollback_listing(listpath, (off_t)old_size, listing_existed);
        return -1;
    }
    if (write_meta_temp(metapath, daydir, entries, n, old_total, metatmp, sizeof(metatmp), err, errcap)) {
        unlink(regtmp);
        rollback_listing(listpath, (off_t)old_size, listing_existed);
        return -1;
    }
    if (rename(regtmp, regpath) != 0) {
        unlink(regtmp); unlink(metatmp);
        rollback_listing(listpath, (off_t)old_size, listing_existed);
        set_err(err, errcap, "cannot publish actor_registry.bin"); return -1;
    }
    if (rename(metatmp, metapath) != 0) {
        unlink(metatmp);
        fprintf(stderr, "realtime: warning: published chat records but could not update meta.json\n");
    }
    char pagespath[PATH_MAX];
    if (!pathf(pagespath, sizeof(pagespath), "%s.pages", listpath)) unlink(pagespath);
    (void)made_levels; (void)created;
    return 0;
}

static int update_ban_database(const char *root, const struct mco_chatlog_entry *entries, size_t n) {
    int changed = 0;
    for (size_t i = 0; i < n; ++i) {
        if (entries[i].type == MESSAGE_TYPE_SERVER_EVENT &&
            (!strncmp(entries[i].content, "was hit with the banhammer", 26) ||
             !strncmp(entries[i].content, "has been unbanned", 17))) changed = 1;
    }
    if (!changed) return 0;
    char dbpath[PATH_MAX], tmp[PATH_MAX];
    if (pathf(dbpath, sizeof(dbpath), "%s/database.json", root) ||
        pathf(tmp, sizeof(tmp), "%s/.database.json.XXXXXX", root)) return -1;
    cJSON *obj = NULL;
    struct stat st;
    int existed = stat(dbpath, &st) == 0;
    if (existed) {
        if (st.st_size > 16 * 1024 * 1024) return -1;
        FILE *fp = fopen(dbpath, "rb");
        if (!fp) return -1;
        char *raw = malloc((size_t)st.st_size + 1);
        if (!raw) { fclose(fp); return -1; }
        size_t got = fread(raw, 1, (size_t)st.st_size, fp);
        fclose(fp);
        raw[got] = 0;
        obj = cJSON_Parse(raw);
        free(raw);
    } else {
        obj = cJSON_CreateObject();
    }
    if (!obj || !cJSON_IsObject(obj)) { cJSON_Delete(obj); return -1; }
    cJSON *bans = cJSON_GetObjectItemCaseSensitive(obj, "banned_players");
    if (bans && !cJSON_IsArray(bans)) { cJSON_Delete(obj); return -1; }
    if (!bans) bans = cJSON_AddArrayToObject(obj, "banned_players");
    if (!bans) { cJSON_Delete(obj); return -1; }
    for (size_t i = 0; i < n; ++i) {
        if (entries[i].type != MESSAGE_TYPE_SERVER_EVENT) continue;
        int add = !strncmp(entries[i].content, "was hit with the banhammer", 26);
        int del = !strncmp(entries[i].content, "has been unbanned", 17);
        if (!add && !del) continue;
        if (add) {
            int exists = 0; cJSON *el;
            cJSON_ArrayForEach(el, bans) {
                const char *s = cJSON_GetStringValue(el);
                if (s && !strcmp(s, entries[i].sender)) { exists = 1; break; }
            }
            if (!exists) {
                cJSON *item = cJSON_CreateString(entries[i].sender);
                if (!item || !cJSON_AddItemToArray(bans, item)) { cJSON_Delete(item); cJSON_Delete(obj); return -1; }
            }
        } else {
            for (int idx = 0; idx < cJSON_GetArraySize(bans); ++idx) {
                cJSON *el = cJSON_GetArrayItem(bans, idx);
                const char *s = cJSON_GetStringValue(el);
                if (s && !strcmp(s, entries[i].sender)) {
                    cJSON_DeleteItemFromArray(bans, idx);
                    --idx;
                }
            }
        }
    }
    char *text = cJSON_PrintUnformatted(obj);
    cJSON_Delete(obj);
    if (!text) return -1;
    int fd = mkstemp(tmp);
    int rc = -1;
    if (fd >= 0) {
        fchmod(fd, existed ? (st.st_mode & 07777) : 0644);
        if (write_all(fd, text, strlen(text)) == 0 && fsync(fd) == 0 && close(fd) == 0) {
            if (rename(tmp, dbpath) == 0) rc = 0;
            else unlink(tmp);
        } else { close(fd); unlink(tmp); }
    }
    cJSON_free(text);
    return rc;
}

static int archive_append(const char *root, const struct mco_chatlog_entry *entries, size_t n,
                          unsigned word_bytes, struct live_appended *out, char *err, size_t errcap) {
    size_t at = 0;
    while (at < n) {
        size_t end = at + 1;
        struct tm d;
        if (!gmtime_r(&entries[at].timestamp, &d)) { set_err(err, errcap, "invalid timestamp"); return -1; }
        while (end < n) {
            struct tm e;
            if (!gmtime_r(&entries[end].timestamp, &e)) { set_err(err, errcap, "invalid timestamp"); return -1; }
            if (e.tm_year != d.tm_year || e.tm_mon != d.tm_mon || e.tm_mday != d.tm_mday) break;
            end++;
        }
        if (append_group(root, entries + at, end - at, word_bytes, out + at, err, errcap)) {
            if (err && errcap && !err[0]) snprintf(err, errcap, "append stage failed at group offset %zu", at);
            return -1;
        }
        at = end;
    }
    if (update_ban_database(root, entries, n) != 0)
        fprintf(stderr, "realtime: warning: could not update database.json bans\n");
    return 0;
}

/* -------- recent-message ring for browser polling -------- */
struct ring_record {
    uint64_t seq;
    uint64_t offset;
    int year, month, day, ban_change;
    char *message;
    char id[80];
};
static struct {
    pthread_mutex_t lock;
    int enabled;
    uint64_t first, last;
    size_t count;
    struct ring_record records[LIVE_RING_CAP];
} ring = { .lock = PTHREAD_MUTEX_INITIALIZER, .first = 1, .last = 0, .count = 0 };

static void ring_add(const struct live_appended *a, const struct mco_chatlog_entry *e) {
    char tmp[2048];
    size_t len;
    if (format_line(tmp, sizeof(tmp), e, &len)) return;
    pthread_mutex_lock(&ring.lock);
    uint64_t seq = ++ring.last;
    size_t idx = (size_t)((seq - 1) % LIVE_RING_CAP);
    if (ring.count == LIVE_RING_CAP) {
        free(ring.records[idx].message);
        ring.first++;
    } else {
        ring.count++;
    }
    struct ring_record *r = &ring.records[idx];
    memset(r, 0, sizeof(*r));
    r->seq = seq;
    r->offset = a->offset;
    r->year = a->year; r->month = a->month; r->day = a->day;
    if (e->type == MESSAGE_TYPE_SERVER_EVENT) {
        if (!strncmp(e->content, "was hit with the banhammer", 26)) r->ban_change = 1;
        else if (!strncmp(e->content, "has been unbanned", 17)) r->ban_change = -1;
    }
    r->message = strdup(tmp);
    if (!r->message) { ring.first = ring.last + 1; ring.count = 0; }
    snprintf(r->id, sizeof(r->id), "%02d.%02d.%02d_%" PRIu64, a->year, a->month, a->day, a->offset);
    pthread_mutex_unlock(&ring.lock);
}

int _mcaLiveInfo(uint64_t *cursor) {
    pthread_mutex_lock(&ring.lock);
    *cursor = ring.last;
    int enabled = ring.enabled;
    pthread_mutex_unlock(&ring.lock);
    return enabled;
}

static void normalize_query_name(char *dst, size_t cap, const char *src) {
    size_t i = 0;
    for (; src[i] && i + 1 < cap; ++i) {
        char c = src[i];
        if (c == '.' || c == '/' || c == '\\') c = '_';
        dst[i] = c;
    }
    dst[i] = 0;
}

int _mcaLiveGetUpdates(uint64_t since, int filter_kind, int y, int m, int d,
                       const char *name, uint64_t *cursor, int *reset,
                       struct mca_live_update **updates, size_t *count) {
    *updates = NULL; *count = 0; *reset = 0;
    char norm[256] = {0};
    if (filter_kind == 2) {
        if (!name || strlen(name) >= sizeof(norm)) { *cursor = 0; return -1; }
        normalize_query_name(norm, sizeof(norm), name);
    }
    pthread_mutex_lock(&ring.lock);
    int enabled = ring.enabled;
    uint64_t latest = ring.last;
    if (!enabled || since > latest || (ring.count && since + 1 < ring.first)) {
        *reset = enabled && (since != latest);
        *cursor = latest;
        pthread_mutex_unlock(&ring.lock);
        return 0;
    }
    if (since == latest) {
        *cursor = latest;
        pthread_mutex_unlock(&ring.lock);
        return 0;
    }
    uint64_t start = since + 1;
    if (ring.count && start < ring.first) start = ring.first;
    if (start < 1) start = 1;
    size_t cap = 16, n = 0;
    struct mca_live_update *list = calloc(cap, sizeof(*list));
    if (!list) { pthread_mutex_unlock(&ring.lock); return -1; }
    uint64_t scanned = since;
    for (uint64_t seq = start; seq <= latest; ++seq) {
        struct ring_record *r = &ring.records[(size_t)((seq - 1) % LIVE_RING_CAP)];
        scanned = seq;
        if (r->message) {
            int match = filter_kind == 0 ||
                (filter_kind == 1 && r->year == y && r->month == m && r->day == d);
            /* sender lives between the kind and timestamp */
            if (filter_kind == 2) {
                match = 0;
                const char *s = strchr(r->message, ' ');
                const char *end = s ? strchr(s + 1, ' ') : NULL;
                size_t sender_len = end ? (size_t)(end - (s + 1)) : 0;
                char sender[128]; size_t l = sender_len < sizeof(sender) - 1 ? sender_len : sizeof(sender) - 1;
                if (s && end && l) { memcpy(sender, s + 1, l); sender[l] = 0; match = strcasecmp(sender, norm) == 0; }
                else match = 0;
            }
            if (match) {
                if (n == cap && cap < LIVE_OUTPUT_MAX) {
                    cap = cap * 2 > LIVE_OUTPUT_MAX ? LIVE_OUTPUT_MAX : cap * 2;
                    struct mca_live_update *p = realloc(list, cap * sizeof(*p));
                    if (!p) { _mcaLiveFreeUpdates(list, n); pthread_mutex_unlock(&ring.lock); return -1; }
                    list = p;
                }
                if (n < LIVE_OUTPUT_MAX) {
                    struct mca_live_update *u = &list[n];
                    memset(u, 0, sizeof(*u));
                    u->seq = r->seq; u->offset = r->offset;
                    u->year = r->year; u->month = r->month; u->day = r->day;
                    u->ban_change = r->ban_change;
                    snprintf(u->id, sizeof(u->id), "%s", r->id);
                    u->message = strdup(r->message);
                    if (!u->message) { _mcaLiveFreeUpdates(list, n); pthread_mutex_unlock(&ring.lock); return -1; }
                    n++;
                    if (n == LIVE_OUTPUT_MAX) break;
                }
            }
        }
    }
    pthread_mutex_unlock(&ring.lock);
    *updates = list; *count = n; *cursor = scanned;
    return 0;
}

void _mcaLiveFreeUpdates(struct mca_live_update *updates, size_t count) {
    for (size_t i = 0; i < count; ++i) free(updates[i].message);
    free(updates);
}

static const char *base_name(const char *path) {
    const char *slash = strrchr(path, '/');
    return slash ? slash + 1 : path;
}

/* Return 1 if database.json contains a position for this source file.
 * Prefer the canonical path; if absent, allow one unique matching basename
 * so an archive and logfile moved together to another directory still resume. */
static int read_logfile_position(const char *root, const char *path, char *key_out, size_t keycap,
                                 off_t *position) {
    char dbpath[PATH_MAX], canonical[PATH_MAX];
    if (pathf(dbpath, sizeof(dbpath), "%s/database.json", root) || !realpath(path, canonical)) return 0;
    struct stat st;
    if (stat(dbpath, &st) != 0 || !S_ISREG(st.st_mode) || st.st_size < 0 || st.st_size > 16 * 1024 * 1024) return 0;
    FILE *fp = fopen(dbpath, "rb");
    if (!fp) return 0;
    char *raw = malloc((size_t)st.st_size + 1);
    if (!raw) { fclose(fp); return 0; }
    size_t got = fread(raw, 1, (size_t)st.st_size, fp);
    fclose(fp);
    raw[got] = 0;
    cJSON *db = cJSON_Parse(raw);
    free(raw);
    int found = 0;
    cJSON *logfiles = db ? cJSON_GetObjectItemCaseSensitive(db, "logfiles") : NULL;
    cJSON *item = logfiles && cJSON_IsObject(logfiles) ? cJSON_GetObjectItemCaseSensitive(logfiles, canonical) : NULL;
    if (item && cJSON_IsNumber(item)) {
        double v = item->valuedouble;
        if (v >= 0 && v <= (double)INT64_MAX && v == (double)(int64_t)v && strlen(canonical) < keycap) {
            *position = (off_t)v;
            strcpy(key_out, canonical);
            found = 1;
        }
    } else if (logfiles && cJSON_IsObject(logfiles)) {
        const char *wanted = base_name(canonical);
        int matches = 0;
        char candidate[PATH_MAX] = {0};
        off_t candidate_pos = 0;
        cJSON *entry;
        cJSON_ArrayForEach(entry, logfiles) {
            if (!entry->string || !cJSON_IsNumber(entry) || strcmp(base_name(entry->string), wanted)) continue;
            double v = entry->valuedouble;
            if (v < 0 || v > (double)INT64_MAX || v != (double)(int64_t)v || strlen(entry->string) >= sizeof(candidate)) continue;
            matches++;
            strcpy(candidate, entry->string);
            candidate_pos = (off_t)v;
        }
        if (matches == 1) {
            strcpy(key_out, candidate);
            *position = candidate_pos;
            found = 1;
        }
    }
    cJSON_Delete(db);
    return found;
}

static int persist_logfile_position(const char *root, const char *key, off_t position) {
    if (position < 0 || position > (off_t)INT64_MAX) return -1;
    char dbpath[PATH_MAX], tmp[PATH_MAX];
    if (!key || !*key || pathf(dbpath, sizeof(dbpath), "%s/database.json", root) ||
        pathf(tmp, sizeof(tmp), "%s/.database.json.XXXXXX", root)) return -1;
    cJSON *db = NULL;
    struct stat st;
    int existed = stat(dbpath, &st) == 0;
    if (existed) {
        if (!S_ISREG(st.st_mode) || st.st_size < 0 || st.st_size > 16 * 1024 * 1024) return -1;
        FILE *fp = fopen(dbpath, "rb");
        if (!fp) return -1;
        char *raw = malloc((size_t)st.st_size + 1);
        if (!raw) { fclose(fp); return -1; }
        size_t got = fread(raw, 1, (size_t)st.st_size, fp);
        fclose(fp);
        raw[got] = 0;
        db = cJSON_Parse(raw);
        free(raw);
    } else {
        db = cJSON_CreateObject();
    }
    if (!db || !cJSON_IsObject(db)) { cJSON_Delete(db); return -1; }
    if (!cJSON_GetObjectItemCaseSensitive(db, "banned_players")) {
        cJSON *empty_bans = cJSON_CreateArray();
        if (!empty_bans || !cJSON_AddItemToObject(db, "banned_players", empty_bans)) {
            cJSON_Delete(empty_bans); cJSON_Delete(db); return -1;
        }
    }
    cJSON *logfiles = cJSON_GetObjectItemCaseSensitive(db, "logfiles");
    if (logfiles && !cJSON_IsObject(logfiles)) { cJSON_Delete(db); return -1; }
    if (!logfiles) {
        logfiles = cJSON_CreateObject();
        if (!logfiles || !cJSON_AddItemToObject(db, "logfiles", logfiles)) { cJSON_Delete(logfiles); cJSON_Delete(db); return -1; }
    }
    cJSON *item = cJSON_GetObjectItemCaseSensitive(logfiles, key);
    if (item && cJSON_IsNumber(item)) cJSON_SetNumberValue(item, (double)position);
    else {
        if (item) cJSON_DeleteItemFromObjectCaseSensitive(logfiles, key);
        item = cJSON_CreateNumber((double)position);
        if (!item || !cJSON_AddItemToObject(logfiles, key, item)) { cJSON_Delete(item); cJSON_Delete(db); return -1; }
    }
    char *text = cJSON_PrintUnformatted(db);
    cJSON_Delete(db);
    if (!text) return -1;
    int fd = mkstemp(tmp), rc = -1;
    if (fd >= 0) {
        fchmod(fd, existed ? (st.st_mode & 07777) : 0644);
        if (write_all(fd, text, strlen(text)) == 0 && fsync(fd) == 0 && close(fd) == 0) {
            if (rename(tmp, dbpath) == 0) rc = 0;
            else unlink(tmp);
        } else { close(fd); unlink(tmp); }
    }
    cJSON_free(text);
    return rc;
}

/* -------- source log tailing, date-state seeding, and watcher thread -------- */
struct watcher {
    char logfile[PATH_MAX];
    char logfile_key[PATH_MAX];
    char root[PATH_MAX];
    enum mco_archiver_type format;
    unsigned poll_ms;
    unsigned word_bytes;
    int timezone_offset;
    unsigned char enable_dst;
    dev_t dev;
    ino_t ino;
    int have_identity;
    off_t committed;
    struct mco_chatlog_entry entry;
    struct mco_chatlog_entry state_committed;
    struct mco_chatlog_entry *batch;
    struct live_appended *appended;
    pthread_t thread;
    atomic_int stop;
    int thread_started;
};
static struct watcher watcher;
static pthread_mutex_t watcher_start_lock = PTHREAD_MUTEX_INITIALIZER;

static int read_line_at(int fd, off_t start, char *dst, size_t cap) {
    size_t used = 0;
    off_t pos = start;
    while (used + 1 < cap) {
        char c;
        ssize_t n = pread(fd, &c, 1, pos);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) break;
        if (c == '\n') break;
        dst[used++] = c;
        pos++;
    }
    if (used && dst[used - 1] == '\r') used--;
    dst[used] = 0;
    return (int)used;
}

static const char *const irssi_markers[] = { "--- Log opened ", "--- Day changed " };
static const char *const znc_markers[] = { "--- DAY CHANGED TO: " };
static const char *const zncb_markers[] = { "--- DAY CHANGED " };

/* Find the last line-start occurrence of any marker before limit. */
static int find_marker(int fd, off_t limit, const char *const *patterns, size_t npats,
                       char *line, size_t linecap, off_t *found_pos, int *matched) {
    const size_t BLOCK = 16384, OVER = 64;
    struct stat st;
    if (fstat(fd, &st) != 0) return -1;
    off_t file_size = st.st_size;
    off_t chunk_end = limit < file_size ? limit : file_size;
    while (chunk_end > 0) {
        off_t chunk_start = chunk_end > (off_t)BLOCK ? chunk_end - (off_t)BLOCK : 0;
        off_t rs = chunk_start > (off_t)OVER ? chunk_start - (off_t)OVER : 0;
        off_t re = chunk_end + (off_t)OVER;
        if (re > file_size) re = file_size;
        size_t rlen = (size_t)(re - rs);
        char *buf = malloc(rlen ? rlen : 1);
        if (!buf) return -1;
        ssize_t got = pread(fd, buf, rlen, rs);
        if (got < 0 && errno == EINTR) got = pread(fd, buf, rlen, rs);
        if (got <= 0) { free(buf); return -1; }
        rlen = (size_t)got;
        off_t best = -1; int bestp = -1;
        for (size_t pi = 0; pi < npats; ++pi) {
            size_t pl = strlen(patterns[pi]);
            if (pl > rlen) continue;
            for (size_t i = rlen - pl + 1; i-- > 0;) {
                off_t g = rs + (off_t)i;
                if (g >= chunk_end || g >= limit) continue;
                if (memcmp(buf + i, patterns[pi], pl)) continue;
                if (g == rs && g > 0) {
                    char prev;
                    if (pread(fd, &prev, 1, g - 1) != 1 || prev != '\n') continue;
                } else if (g > 0 && buf[i - 1] != '\n') continue;
                if (g > best) { best = g; bestp = (int)pi; }
                break;
            }
        }
        free(buf);
        if (best >= 0) {
            *found_pos = best;
            *matched = bestp;
            return read_line_at(fd, best, line, linecap) > 0 ? 0 : -1;
        }
        if (chunk_start == 0) break;
        chunk_end = chunk_start;
    }
    return 0;
}

static void seed_entry_state(int fd, off_t end, struct watcher *w) {
    if (w->format == ARCHIVER_WEECHAT) return;
    const char *const *pats = w->format == ARCHIVER_IRSSI ? irssi_markers :
                              w->format == ARCHIVER_ZNC ? znc_markers : zncb_markers;
    size_t np = w->format == ARCHIVER_IRSSI ? 2 : 1;
    char line[1024]; off_t pos = 0; int matched = -1;
    if (find_marker(fd, end, pats, np, line, sizeof(line), &pos, &matched) != 0 || matched < 0) {
        fprintf(stderr, "realtime: source has no prior day header; waiting for one before %s lines can be parsed\n",
                w->format == ARCHIVER_IRSSI ? "irssi" : "znc");
        return;
    }
    struct mco_chatlog_entry tmp = w->entry;
    tmp.type = MESSAGE_TYPE_UNKNOWN;
    if (w->format == ARCHIVER_IRSSI) {
        if (matched == 0) { /* Log opened */
            memset(tmp.irssi_date, 0, sizeof(tmp.irssi_date));
            _mcoParseChatlogEntry(line, &tmp, w->format);
            memcpy(w->entry.irssi_date, tmp.irssi_date, sizeof(w->entry.irssi_date));
        } else {
            /* Day changed keeps time-of-day/seconds from the latest Log opened,
             * while regular IRSSI lines overwrite only HH:MM. */
            struct tm tm;
            memset(&tm, 0, sizeof(tm));
            char *rest = strstr(line, "--- Day changed ");
            if (rest && strptime(rest + 16, "%a %b %d %Y", &tm)) {
                int sec = 0;
                char opened[1024]; off_t opos = 0; int om = -1;
                if (find_marker(fd, pos, irssi_markers, 1, opened, sizeof(opened), &opos, &om) == 0 && om == 0) {
                    struct tm otm; memset(&otm, 0, sizeof(otm));
                    char *o = strstr(opened, " opened ");
                    if (o && strptime(o + 8, "%a %b %d %H:%M:%S %Y", &otm))
                        sec = otm.tm_sec;
                }
                char datepart[32];
                strftime(datepart, sizeof(datepart), "%a %b %d", &tm);
                if (snprintf(w->entry.irssi_date, sizeof(w->entry.irssi_date), "%s 00:00:%02d %04d",
                             datepart, sec, tm.tm_year + 1900) >= (int)sizeof(w->entry.irssi_date))
                    w->entry.irssi_date[0] = 0;
            }
        }
    } else {
        memset(tmp.irssi_date, 0, sizeof(tmp.irssi_date));
        _mcoParseChatlogEntry(line, &tmp, w->format);
        memcpy(w->entry.irssi_date, tmp.irssi_date, sizeof(w->entry.irssi_date));
    }
    w->entry.type = MESSAGE_TYPE_UNKNOWN;
}

static off_t initial_offset_without_partial_line(int fd, off_t size) {
    if (size <= 0) return 0;
    char c;
    if (pread(fd, &c, 1, size - 1) != 1 || c == '\n') return size;
    off_t p = size - 1;
    char buf[4096];
    while (p > 0) {
        off_t start = p > (off_t)sizeof(buf) ? p - (off_t)sizeof(buf) : 0;
        ssize_t got = pread(fd, buf, (size_t)(p - start), start);
        if (got <= 0) break;
        for (ssize_t i = got; i-- > 0;) if (buf[i] == '\n') return start + i + 1;
        p = start;
    }
    return 0;
}

static int setup_source(struct watcher *w, int initial) {
    int fd = open(w->logfile, O_RDONLY | O_NONBLOCK | O_CLOEXEC);
    if (fd < 0) return -1;
    struct stat st;
    if (fstat(fd, &st) != 0 || !S_ISREG(st.st_mode) || st.st_size < 0) { close(fd); return -1; }
    if (initial || !w->have_identity || w->dev != st.st_dev || w->ino != st.st_ino || st.st_size < w->committed) {
        if (!initial && w->have_identity && (w->dev != st.st_dev || w->ino != st.st_ino)) {
            fprintf(stderr, "realtime: source file rotated; reading replacement from the beginning\n");
        }
        w->dev = st.st_dev; w->ino = st.st_ino; w->have_identity = 1;
        memset(&w->entry, 0, sizeof(w->entry));
        w->entry.timezone_offset = w->timezone_offset;
        w->entry.enable_dst = w->enable_dst;
        if (initial) {
            off_t saved = 0;
            char saved_key[PATH_MAX] = {0};
            if (read_logfile_position(w->root, w->logfile, saved_key, sizeof(saved_key), &saved)) {
                snprintf(w->logfile_key, sizeof(w->logfile_key), "%s", saved_key);
                if (saved <= st.st_size) {
                    w->committed = saved;
                    fprintf(stderr, "realtime: resuming %s at saved byte %lld\n", w->logfile, (long long)saved);
                } else {
                    w->committed = 0;
                    fprintf(stderr, "realtime: saved position is past EOF for %s; reading from the beginning\n", w->logfile);
                }
            } else {
                char canonical[PATH_MAX];
                snprintf(w->logfile_key, sizeof(w->logfile_key), "%s", realpath(w->logfile, canonical) ? canonical : w->logfile);
                w->committed = initial_offset_without_partial_line(fd, st.st_size);
                fprintf(stderr, "realtime: no saved position for %s; starting at byte %lld\n", w->logfile, (long long)w->committed);
            }
            seed_entry_state(fd, w->committed, w);
        } else {
            w->committed = 0;
        }
        w->state_committed = w->entry;
    }
    close(fd);
    return 0;
}

static void sleep_poll(struct watcher *w) {
    unsigned remaining = w->poll_ms;
    while (remaining && !atomic_load(&w->stop)) {
        unsigned chunk = remaining > 100 ? 100 : remaining;
        struct timespec ts = { .tv_sec = chunk / 1000, .tv_nsec = (long)(chunk % 1000) * 1000000L };
        nanosleep(&ts, NULL);
        remaining -= chunk;
    }
}

static int poll_source(struct watcher *w) {
    int fd = open(w->logfile, O_RDONLY | O_NONBLOCK | O_CLOEXEC);
    if (fd < 0) return 0;
    struct stat st;
    if (fstat(fd, &st) != 0 || !S_ISREG(st.st_mode) || st.st_size < 0) { close(fd); return 0; }
    if (!w->have_identity || w->dev != st.st_dev || w->ino != st.st_ino || st.st_size < w->committed) {
        if (w->have_identity && (w->dev != st.st_dev || w->ino != st.st_ino))
            fprintf(stderr, "realtime: source file rotated; reading replacement from the beginning\n");
        w->dev = st.st_dev; w->ino = st.st_ino; w->have_identity = 1;
        w->committed = 0;
        memset(&w->entry, 0, sizeof(w->entry));
        w->entry.timezone_offset = w->timezone_offset;
        w->entry.enable_dst = w->enable_dst;
        w->state_committed = w->entry;
    }
    if ((off_t)st.st_size <= w->committed) { close(fd); return 0; }
    FILE *fp = fdopen(fd, "rb");
    if (!fp) { close(fd); return 0; }
    if (fseeko(fp, w->committed, SEEK_SET)) { fclose(fp); return 0; }
    char *line = NULL; size_t cap = 0;
    size_t bn = 0;
    off_t last_pos = w->committed;
    off_t committed_before = w->committed;
    off_t bytes = 0;
    int rc = 0;
    for (;;) {
        ssize_t raw_n = getline(&line, &cap, fp);
        if (raw_n <= 0) break;
        ssize_t n = raw_n;
        if (line[n - 1] != '\n') break; /* partial trailing line: wait */
        off_t after = ftello(fp);
        while (n > 0 && (line[n - 1] == '\n' || line[n - 1] == '\r')) line[--n] = 0;
        int ok = _mcoParseChatlogEntry(line, &w->entry, w->format);
        if (ok && w->entry.type != MESSAGE_TYPE_UNKNOWN && w->entry.timestamp > 0) {
            for (size_t k = 0; k < MCO_MAX_NAME_LENGTH; ++k) {
                char *s = w->entry.sender + k;
                if (*s == '/' || *s == '\\') *s = '-';
            }
            w->batch[bn++] = w->entry;
            if (bn == LIVE_BATCH_MAX) {
                char err[256] = {0};
                pthread_rwlock_wrlock(&archive_lock);
                int ar = archive_append(w->root, w->batch, bn, w->word_bytes, w->appended, err, sizeof(err));
                pthread_rwlock_unlock(&archive_lock);
                if (ar != 0) {
                    fprintf(stderr, "realtime: append failed: %s\n", err[0] ? err : "I/O error");
                    w->entry = w->state_committed;
                    rc = -1; goto done;
                }
                for (size_t k = 0; k < bn; ++k) ring_add(&w->appended[k], &w->batch[k]);
                w->committed = after;
                w->state_committed = w->entry;
                bn = 0;
            }
        }
        last_pos = after;
        bytes += raw_n;
        if (bytes >= LIVE_READ_LIMIT) break;
    }
    if (!rc && bn) {
        char err[256] = {0};
        pthread_rwlock_wrlock(&archive_lock);
        int ar = archive_append(w->root, w->batch, bn, w->word_bytes, w->appended, err, sizeof(err));
        pthread_rwlock_unlock(&archive_lock);
        if (ar != 0) {
            fprintf(stderr, "realtime: append failed: %s\n", err[0] ? err : "I/O error");
            w->entry = w->state_committed;
            rc = -1; goto done;
        }
        for (size_t k = 0; k < bn; ++k) ring_add(&w->appended[k], &w->batch[k]);
        bn = 0;
    }
    if (!rc) {
        w->committed = last_pos;
        w->state_committed = w->entry;
        if (w->committed != committed_before) {
            pthread_rwlock_wrlock(&archive_lock);
            if (persist_logfile_position(w->root, w->logfile_key, w->committed) != 0)
                fprintf(stderr, "realtime: warning: could not save source position in database.json\n");
            pthread_rwlock_unlock(&archive_lock);
        }
    }
 done:
    free(line);
    fclose(fp);
    return rc;
}

static void *watcher_main(void *arg) {
    struct watcher *w = arg;
    while (!atomic_load(&w->stop)) {
        poll_source(w);
        sleep_poll(w);
    }
    return NULL;
}

int _mcaLiveStart(const struct mca_live_config *cfg) {
    if (!cfg || !cfg->logfile || !cfg->format || cfg->poll_ms < 100 || cfg->poll_ms > 600000) return -1;
    enum mco_archiver_type fmt;
    if (!strcmp(cfg->format, "weechat")) fmt = ARCHIVER_WEECHAT;
    else if (!strcmp(cfg->format, "irssi")) fmt = ARCHIVER_IRSSI;
    else if (!strcmp(cfg->format, "znc")) fmt = ARCHIVER_ZNC;
    else if (!strcmp(cfg->format, "znc-b")) fmt = ARCHIVER_ZNC_B;
    else { fprintf(stderr, "realtime: unknown format '%s' (use weechat, irssi, znc or znc-b)\n", cfg->format); return -1; }
    const char *ws = getenv("MCA_REGISTRY_WORD_BYTES");
    unsigned width = (unsigned)sizeof(unsigned long);
    if (ws) {
        if (!strcmp(ws, "4")) width = 4;
        else if (!strcmp(ws, "8")) width = 8;
        else { fprintf(stderr, "realtime: MCA_REGISTRY_WORD_BYTES must be 4 or 8\n"); return -1; }
    }
    pthread_mutex_lock(&watcher_start_lock);
    if (watcher.thread_started) { pthread_mutex_unlock(&watcher_start_lock); return -1; }
    memset(&watcher, 0, sizeof(watcher));
    if (strlen(cfg->logfile) >= sizeof(watcher.logfile)) { pthread_mutex_unlock(&watcher_start_lock); return -1; }
    strcpy(watcher.logfile, cfg->logfile);
    strcpy(watcher.root, "output");
    watcher.format = fmt;
    watcher.poll_ms = cfg->poll_ms;
    watcher.word_bytes = width;
    watcher.timezone_offset = cfg->timezone_offset;
    watcher.enable_dst = cfg->enable_dst;
    watcher.batch = calloc(LIVE_BATCH_MAX, sizeof(*watcher.batch));
    watcher.appended = calloc(LIVE_BATCH_MAX, sizeof(*watcher.appended));
    if (!watcher.batch || !watcher.appended) { free(watcher.batch); free(watcher.appended); pthread_mutex_unlock(&watcher_start_lock); return -1; }
    if (setup_source(&watcher, 1) != 0) {
        fprintf(stderr, "realtime: cannot read logfile '%s'\n", cfg->logfile);
        free(watcher.batch); free(watcher.appended); pthread_mutex_unlock(&watcher_start_lock); return -1;
    }
    char stale[PATH_MAX];
    if (!pathf(stale, sizeof(stale), "%s/players.sqlite3", watcher.root) && unlink(stale) != 0 && errno != ENOENT) {
        fprintf(stderr, "realtime: cannot remove stale players.sqlite3\n");
        free(watcher.batch); free(watcher.appended); pthread_mutex_unlock(&watcher_start_lock); return -1;
    }
    atomic_store(&watcher.stop, 0);
    pthread_mutex_lock(&ring.lock);
    ring.enabled = 1;
    pthread_mutex_unlock(&ring.lock);
    if (pthread_create(&watcher.thread, NULL, watcher_main, &watcher) != 0) {
        pthread_mutex_lock(&ring.lock); ring.enabled = 0; pthread_mutex_unlock(&ring.lock);
        free(watcher.batch); free(watcher.appended); pthread_mutex_unlock(&watcher_start_lock); return -1;
    }
    watcher.thread_started = 1;
    pthread_mutex_unlock(&watcher_start_lock);
    fprintf(stderr, "realtime: watching %s (%s), new lines only, starting at byte %lld\n",
            cfg->logfile, cfg->format, (long long)watcher.committed);
    return 0;
}

void _mcaLiveStop(void) {
    pthread_mutex_lock(&watcher_start_lock);
    if (watcher.thread_started) {
        atomic_store(&watcher.stop, 1);
        pthread_join(watcher.thread, NULL);
        watcher.thread_started = 0;
    }
    pthread_mutex_lock(&ring.lock);
    ring.enabled = 0;
    pthread_mutex_unlock(&ring.lock);
    free(watcher.batch); watcher.batch = NULL;
    free(watcher.appended); watcher.appended = NULL;
    pthread_mutex_unlock(&watcher_start_lock);
}
