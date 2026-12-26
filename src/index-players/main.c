// Distributed under the Boost Software License, Version 1.0 (see LICENSE.txt).
#define _POSIX_C_SOURCE 200809L
#define _FILE_OFFSET_BITS 64
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <inttypes.h>
#include <limits.h>
#include <sqlite3.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

struct builder {
    sqlite3 *db;
    sqlite3_stmt *day, *player;
    const char *date[3];
    int word_bytes;
};

static int join(char dst[PATH_MAX], const char *dir, const char *name) {
    int n = snprintf(dst, PATH_MAX, "%s/%s", dir, name);
    if (n >= 0 && n < PATH_MAX) return 0;
    fprintf(stderr, "%s/%s: path too long\n", dir, name);
    return -1;
}

static int sql_error(struct builder *b) {
    fprintf(stderr, "building players.sqlite3: %s\n", sqlite3_errmsg(b->db));
    return -1;
}

static int exec_sql(struct builder *b, const char *sql) {
    return sqlite3_exec(b->db, sql, NULL, NULL, NULL) == SQLITE_OK ? 0 : sql_error(b);
}

static int prepare(struct builder *b) {
    if (exec_sql(b,
        "BEGIN; PRAGMA application_id=1296253264; PRAGMA user_version=1;"
        "CREATE TABLE days(id INTEGER PRIMARY KEY,y TEXT NOT NULL,m TEXT NOT NULL,d TEXT NOT NULL);"
        "CREATE TABLE players(name TEXT COLLATE NOCASE NOT NULL,day INTEGER NOT NULL,"
        "n INTEGER NOT NULL,PRIMARY KEY(name,day)) WITHOUT ROWID;"
        "CREATE TABLE config(word_bytes INTEGER NOT NULL);")) return -1;
    if (exec_sql(b, b->word_bytes == 4 ? "INSERT INTO config VALUES(4)" :
                                         "INSERT INTO config VALUES(8)")) return -1;
    if (sqlite3_prepare_v2(b->db, "INSERT INTO days(y,m,d) VALUES(?,?,?)", -1,
                           &b->day, NULL) != SQLITE_OK ||
        sqlite3_prepare_v2(b->db, "INSERT INTO players(name,day,n) VALUES(?,?,?) "
                           "ON CONFLICT(name,day) DO UPDATE SET n=n+excluded.n", -1,
                           &b->player, NULL) != SQLITE_OK) return sql_error(b);
    return 0;
}

static int insert_day(struct builder *b, sqlite3_int64 *id) {
    for (int i = 0; i < 3; i++) {
        if (sqlite3_bind_text(b->day, i + 1, b->date[i], -1, SQLITE_TRANSIENT) != SQLITE_OK)
            return sql_error(b);
    }
    if (sqlite3_step(b->day) != SQLITE_DONE || sqlite3_reset(b->day) != SQLITE_OK)
        return sql_error(b);
    *id = sqlite3_last_insert_rowid(b->db);
    return 0;
}

static int read_registry(struct builder *b, const char *path, FILE *fp, uint64_t size) {
    sqlite3_int64 day;
    if (insert_day(b, &day)) return -1;
    const unsigned stride = 2u * (unsigned)b->word_bytes;
    for (uint64_t pos = 0; pos < size;) {
        char name[128];
        uint32_t count;
        if (fread(name, 1, sizeof(name), fp) != sizeof(name) ||
            fread(&count, sizeof(count), 1, fp) != 1 || !memchr(name, 0, sizeof(name))) {
            fprintf(stderr, "%s: invalid registry header at byte %" PRIu64 "\n", path, pos);
            return -1;
        }
        pos += sizeof(name) + sizeof(count);
        if (pos > size || count > (size - pos) / stride) {
            fprintf(stderr, "%s: references for '%s' extend past EOF at byte %" PRIu64 "\n",
                    path, name, pos);
            return -1;
        }
        pos += (uint64_t)count * stride;
        if (count && fseeko(fp, (off_t)pos, SEEK_SET)) { perror(path); return -1; }
        if (sqlite3_bind_text(b->player, 1, name, -1, SQLITE_TRANSIENT) != SQLITE_OK ||
            sqlite3_bind_int64(b->player, 2, day) != SQLITE_OK ||
            sqlite3_bind_int64(b->player, 3, count) != SQLITE_OK ||
            sqlite3_step(b->player) != SQLITE_DONE || sqlite3_reset(b->player) != SQLITE_OK)
            return sql_error(b);
    }
    return 0;
}

// Without a registry the scanner can still answer CLI queries from actors/NAME.bin.
// Listing-only days, on the other hand, produce no actor matches.
static int check_legacy(const char *dir) {
    char path[PATH_MAX];
    if (join(path, dir, "actors")) return -1;
    DIR *dp = opendir(path);
    if (!dp) {
        if (errno == ENOENT || errno == ENOTDIR) return 0;
        perror(path);
        return -1;
    }
    int rc = 0;
    for (;;) {
        errno = 0;
        struct dirent *e = readdir(dp);
        if (!e) {
            if (errno) { perror(path); rc = -1; }
            break;
        }
        size_t n = strlen(e->d_name);
        if (n >= 4 && !strcmp(e->d_name + n - 4, ".bin")) {
            fprintf(stderr, "%s/%s: legacy actor file without actor_registry.bin\n", path, e->d_name);
            rc = -1;
            break;
        }
    }
    if (closedir(dp)) { perror(path); rc = -1; }
    return rc;
}

static int visit_day(struct builder *b, const char *dir) {
    char path[PATH_MAX];
    if (join(path, dir, "actor_registry.bin")) return -1;
    int fd = open(path, O_RDONLY | O_NONBLOCK);
    if (fd < 0) {
        if (errno == ENOENT) return check_legacy(dir);
        if (errno == ENOTDIR) return 0;
        perror(path);
        return -1;
    }
    struct stat st;
    if (fstat(fd, &st)) { perror(path); close(fd); return -1; }
    if (!S_ISREG(st.st_mode) || st.st_size < 0) {
        fprintf(stderr, "%s: registry must be a regular file\n", path);
        close(fd);
        return -1;
    }
    FILE *fp = fdopen(fd, "rb");
    if (!fp) { perror(path); close(fd); return -1; }
    int rc = read_registry(b, path, fp, (uint64_t)st.st_size);
    if (fclose(fp)) { perror(path); rc = -1; }
    return rc;
}

// Match actor_registry.c, including ties like 001 and 1, without integer overflow.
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

static int walk(struct builder *b, const char *dir, int depth) {
    struct dirent **list;
    int n = scandir(dir, &list, date_part, by_number);
    if (n < 0) {
        if (depth && (errno == ENOENT || errno == ENOTDIR)) return 0;
        perror(dir);
        return -1;
    }
    int rc = 0;
    for (int i = 0; i < n; ++i) {
        if (!rc) {
            char path[PATH_MAX];
            b->date[depth] = list[i]->d_name;
            if (join(path, dir, b->date[depth])) rc = -1;
            else rc = depth == 2 ? visit_day(b, path) : walk(b, path, depth + 1);
        }
        free(list[i]);
    }
    free(list);
    return rc;
}

// Never attach another database's recovery files to the replacement index.
static int publish(const char *root, const char *tmp, const char *dest) {
    const char *const sidecars[] = { "players.sqlite3-journal", "players.sqlite3-wal", "players.sqlite3-shm" };
    for (size_t i = 0; i < sizeof(sidecars) / sizeof(sidecars[0]); ++i) {
        char path[PATH_MAX];
        struct stat st;
        if (join(path, root, sidecars[i])) return -1;
        if (!lstat(path, &st)) {
            fprintf(stderr, "%s: SQLite sidecar present; refusing offline replacement\n", path);
            return -1;
        }
        if (errno != ENOENT) { perror(path); return -1; }
    }
    if (rename(tmp, dest)) { perror(dest); return -1; }
    return 0;
}

int main(int argc, char **argv) {
    if (argc != 2 || !*argv[1]) { fprintf(stderr, "usage: mca-index-players OUTPUT_DIR\n"); return 2; }
    struct builder b = { .word_bytes = sizeof(unsigned long) };
    const char *width = getenv("MCA_REGISTRY_WORD_BYTES");
    if (width) {
        if (!strcmp(width, "4")) b.word_bytes = 4;
        else if (!strcmp(width, "8")) b.word_bytes = 8;
        else { fprintf(stderr, "MCA_REGISTRY_WORD_BYTES must be 4 or 8\n"); return 2; }
    }
    char dest[PATH_MAX], tmp[PATH_MAX];
    if (join(dest, argv[1], "players.sqlite3") || join(tmp, argv[1], "players.sqlite3.XXXXXX")) return 1;
    int fd = mkstemp(tmp);
    if (fd < 0) { perror(tmp); return 1; }
    int rc = -1;
    if (close(fd)) perror(tmp);
    else if (sqlite3_open_v2(tmp, &b.db, SQLITE_OPEN_READWRITE, NULL) != SQLITE_OK) sql_error(&b);
    else if (!prepare(&b) && !walk(&b, argv[1], 0)) rc = exec_sql(&b, "COMMIT");
    sqlite3_finalize(b.day);
    sqlite3_finalize(b.player);
    if (sqlite3_close(b.db) != SQLITE_OK) rc = sql_error(&b);
    if (!rc) rc = publish(argv[1], tmp, dest);
    if (rc && unlink(tmp)) perror(tmp);
    return rc ? 1 : 0;
}
