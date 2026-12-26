// Distributed under the Boost Software License, Version 1.0 (see LICENSE.txt).
#include <mcoc/actor_registry.h>
#ifdef MCA_WITH_PLAYER_INDEX
#include <mcoc/player_index.h>
#endif

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

struct search {
    struct mca_actor_query q;
    mca_actor_visit visit;
    void *context;
    const char *date[3];
    size_t word_bytes;
};

struct ref { uint64_t offset, length; };
struct run {
    uint64_t start, count, pos;
    struct ref head;
};
struct index_file {
    FILE *fp;
    size_t stride;
    int legacy;
    struct run *runs;
    size_t used, capacity;
    uint64_t count;
};

static int join(char dest[PATH_MAX], const char *dir, const char *name) {
    int n = snprintf(dest, PATH_MAX, "%s/%s", dir, name);
    return n >= 0 && n < PATH_MAX ? 0 : -1;
}

// O_NONBLOCK avoids hanging on a non-regular file before we can fstat it.
static int open_file(const char *path, uint64_t *size) {
    int fd = open(path, O_RDONLY | O_NONBLOCK);
    if (fd < 0) return -1;
    struct stat st;
    if (fstat(fd, &st) < 0 || !S_ISREG(st.st_mode) || st.st_size < 0) {
        close(fd);
        errno = EIO;
        return -1;
    }
    *size = (uint64_t)st.st_size;
    return fd;
}

static int add_run(struct index_file *idx, uint64_t start, uint64_t count) {
    if (idx->used == idx->capacity) {
        if (idx->capacity > SIZE_MAX / sizeof(*idx->runs) / 2) return -1;
        size_t cap = idx->capacity ? 2 * idx->capacity : 1;
        void *p = realloc(idx->runs, cap * sizeof(*idx->runs));
        if (!p) return -1;
        idx->runs = p;
        idx->capacity = cap;
    }
    idx->runs[idx->used++] = (struct run){ .start = start, .count = count };
    idx->count += count; // disjoint extents, all inside one file
    return 0;
}

static int read_registry(const struct search *s, struct index_file *idx, uint64_t size) {
    uint64_t pos = 0;
    while (pos < size) {
        char name[128];
        uint32_t count;
        if (fseeko(idx->fp, (off_t)pos, SEEK_SET) ||
            fread(name, 1, sizeof(name), idx->fp) != sizeof(name) ||
            !memchr(name, 0, sizeof(name)) || fread(&count, sizeof(count), 1, idx->fp) != 1)
            return -1;
        pos += sizeof(name) + sizeof(count);
        if (pos > size || count > (size - pos) / idx->stride) return -1;
        if (!strcasecmp(name, s->q.name)) {
            if (add_run(idx, pos, count)) return -1;
            if (s->q.seen_only) break;
        }
        pos += (uint64_t)count * idx->stride;
    }
    return 0;
}

// Read fields separately: neither format has padding between fields.
static int read_ref(struct index_file *idx, struct run *run, int reverse) {
    uint64_t i = reverse ? run->count - 1 - run->pos : run->pos;
    if (fseeko(idx->fp, (off_t)(run->start + i * idx->stride), SEEK_SET)) return -1;
    if (idx->legacy) {
        long offset;
        int length;
        if (fread(&offset, sizeof(offset), 1, idx->fp) != 1 || offset < 0 ||
            fread(&length, sizeof(length), 1, idx->fp) != 1 || length <= 0) return -1;
        run->head = (struct ref){ (uint64_t)offset, (uint64_t)length };
    } else if (idx->stride == 2 * sizeof(uint32_t)) {
        uint32_t pair[2];
        if (fread(pair, sizeof(pair), 1, idx->fp) != 1) return -1;
        run->head = (struct ref){ pair[0], pair[1] };
    } else {
        uint64_t pair[2];
        if (fread(pair, sizeof(pair), 1, idx->fp) != 1) return -1;
        run->head = (struct ref){ pair[0], pair[1] };
    }
    return 0;
}

static int visit_message(struct search *s, int listing, uint64_t size, struct ref ref) {
    // Translator records are roughly 1 KiB. Allow larger archives, but do not
    // let a damaged reference into a large/sparse listing exhaust memory.
    if (!ref.length || ref.length > 1024 * 1024 || ref.offset > size ||
        ref.length > size - ref.offset) return -1;
    size_t len = (size_t)ref.length;
    char *line = malloc(len + 1);
    if (!line) return -1;
    int rc = -1;
    for (size_t n = 0; n < len;) {
        ssize_t got = pread(listing, line + n, len - n, (off_t)(ref.offset + n));
        if (got < 0 && errno == EINTR) continue;
        if (got <= 0) goto done;
        n += (size_t)got;
    }
    if (memchr(line, 0, len)) goto done;
    if (line[len - 1] == '\n') --len;
    line[len] = 0;
    rc = s->visit(s->context, s->date[0], s->date[1], s->date[2], ref.offset, line);
done:
    free(line);
    return rc;
}

static int visit_runs(struct search *s, struct index_file *idx, int listing, uint64_t size) {
    // Usual case: jump directly to the selected part of this actor's table.
    if (idx->used == 1) {
        idx->runs[0].pos = s->q.skip;
        s->q.skip = 0;
    }
    // Older writers could emit distinct blocks for nicknames differing only
    // by case. Merge these already-ordered runs by listing offset, not by name.
    for (size_t i = 0; i < idx->used; ++i) {
        struct run *r = &idx->runs[i];
        if (r->pos < r->count && read_ref(idx, r, s->q.newest_messages)) return -1;
    }
    for (;;) {
        struct run *next = NULL;
        for (size_t i = 0; i < idx->used; ++i) {
            struct run *r = &idx->runs[i];
            if (r->pos < r->count && (!next || (s->q.newest_messages ?
                r->head.offset > next->head.offset : r->head.offset < next->head.offset))) next = r;
        }
        if (!next) return 0;
        if (s->q.skip) --s->q.skip;
        else {
            if (visit_message(s, listing, size, next->head)) return -1;
            if (!--s->q.limit) return 0;
        }
        if (++next->pos < next->count && read_ref(idx, next, s->q.newest_messages)) return -1;
    }
}

static int visit_day(struct search *s, const char *dir, const uint64_t *indexed_count) {
    char path[PATH_MAX];
    struct index_file idx = { .stride = 2 * s->word_bytes };
    uint64_t size;
    if (join(path, dir, "actor_registry.bin")) return -1;
    int fd = open_file(path, &size);
    if (fd < 0 && indexed_count) return -1;
    if (fd < 0 && errno == ENOENT && s->q.allow_legacy && !strpbrk(s->q.name, "/\\")) {
        // Preserve the original CLI's exact-case per-actor filename lookup.
        int n = snprintf(path, sizeof(path), "%s/actors/%s.bin", dir, s->q.name);
        if (n < 0 || (size_t)n >= sizeof(path)) return -1;
        fd = open_file(path, &size);
        idx.legacy = 1;
        idx.stride = sizeof(long) + sizeof(int);
    }
    if (fd < 0) return errno == ENOENT || errno == ENOTDIR ? 0 : -1;
    idx.fp = fdopen(fd, "rb");
    if (!idx.fp) { close(fd); return -1; }

    int rc;
    if (idx.legacy) rc = size % idx.stride ? -1 : add_run(&idx, 0, size / idx.stride);
    else rc = read_registry(s, &idx, size);
    if (indexed_count && idx.count != *indexed_count) rc = -1;
    if (!rc && idx.used) {
        uint64_t n = s->q.seen_only ? 1 : idx.count;
        if (s->q.skip >= n) s->q.skip -= n;
        else if (s->q.seen_only) {
            rc = s->visit(s->context, s->date[0], s->date[1], s->date[2], 0, NULL);
            --s->q.limit;
        } else {
            if (join(path, dir, "listing.txt") || (fd = open_file(path, &size)) < 0) rc = -1;
            else {
                rc = visit_runs(s, &idx, fd, size);
                close(fd);
            }
        }
    }
    free(idx.runs);
    fclose(idx.fp);
    return rc;
}

static int date_part(const struct dirent *e) {
    return *e->d_name && e->d_name[strspn(e->d_name, "0123456789")] == 0;
}

static int by_number(const struct dirent **left, const struct dirent **right) {
    const char *a = (*left)->d_name, *b = (*right)->d_name;
    a += strspn(a, "0");
    b += strspn(b, "0");
    size_t al = strlen(a), bl = strlen(b);
    if (al != bl) return al < bl ? -1 : 1;
    int cmp = strcmp(a, b);
    return cmp ? cmp : strcmp((*left)->d_name, (*right)->d_name);
}

static int walk(struct search *s, const char *dir, int depth) {
    struct dirent **list;
    int n = scandir(dir, &list, date_part, by_number);
    if (n < 0) return errno == ENOENT || errno == ENOTDIR ? 0 : -1;
    int rc = 0;
    for (int i = 0; !rc && s->q.limit && i < n; ++i) {
        const char *name = list[s->q.newest_days ? n - i - 1 : i]->d_name;
        char path[PATH_MAX];
        s->date[depth] = name;
        if (join(path, dir, name)) rc = -1;
        else rc = depth == 2 ? visit_day(s, path, NULL) : walk(s, path, depth + 1);
    }
    for (int i = 0; i < n; ++i) free(list[i]);
    free(list);
    return rc;
}

#ifdef MCA_WITH_PLAYER_INDEX
struct indexed_search { const char *root; struct search *s; };

static int indexed_day(void *ctx, const char *const parts[3], uint64_t count, unsigned width) {
    struct indexed_search *query = ctx;
    struct search *s = query->s;
    uint64_t rows = s->q.seen_only ? 1 : count;
    if (s->q.skip >= rows) { s->q.skip -= rows; return 0; }
    if (s->q.seen_only) {
        if (s->visit(s->context, parts[0], parts[1], parts[2], 0, NULL)) return -1;
        --s->q.limit;
    } else {
        char path[PATH_MAX];
        int n = snprintf(path, sizeof(path), "%s/%s/%s/%s", query->root, parts[0], parts[1], parts[2]);
        if (n < 0 || (size_t)n >= sizeof(path)) return -1;
        memcpy(s->date, parts, sizeof(s->date));
        s->word_bytes = width;
        if (visit_day(s, path, &count)) return -1;
    }
    return !s->q.limit;
}
#endif

int mca_actor_search(const char *root, const struct mca_actor_query *query,
                     mca_actor_visit visit, void *context) {
    if (!root || !query || !query->name || !visit) return -1;
    struct search s = { .q = *query, .visit = visit, .context = context,
                        .word_bytes = sizeof(unsigned long) };
    const char *width = getenv("MCA_REGISTRY_WORD_BYTES");
    if (width) {
        if (!strcmp(width, "4")) s.word_bytes = 4;
        else if (!strcmp(width, "8")) s.word_bytes = 8;
        else return -1;
    }
    if (!s.q.limit) return 0;
#ifdef MCA_WITH_PLAYER_INDEX
    struct indexed_search ctx = { root, &s };
    int rc = mca_player_days(root, query->name, query->newest_days, width ? s.word_bytes : 0,
                             indexed_day, &ctx);
    if (rc != 1) return rc;
#endif
    return walk(&s, root, 0);
}
