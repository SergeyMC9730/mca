// Distributed under the Boost Software License, Version 1.0 (see LICENSE.txt).
#include <mcoc/player_index.h>
#include <sqlite3.h>
#include <sys/stat.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>

static int integer(sqlite3 *db, const char *sql, sqlite3_int64 *value) {
    sqlite3_stmt *stmt = NULL;
    int ok = sqlite3_prepare_v2(db, sql, -1, &stmt, NULL) == SQLITE_OK &&
             sqlite3_step(stmt) == SQLITE_ROW && sqlite3_column_type(stmt, 0) == SQLITE_INTEGER;
    if (ok) {
        *value = sqlite3_column_int64(stmt, 0);
        ok = sqlite3_step(stmt) == SQLITE_DONE;
    }
    sqlite3_finalize(stmt);
    return ok;
}

int mca_player_days(const char *root, const char *name, int reverse, unsigned requested_width,
                    mca_player_day visit, void *context) {
    char path[PATH_MAX];
    int len = snprintf(path, sizeof(path), "%s/players.sqlite3", root);
    if (len < 0 || (size_t)len >= sizeof(path)) return -1;
    struct stat st;
    if (stat(path, &st)) return errno == ENOENT ? 1 : -1;
    if (!S_ISREG(st.st_mode)) return -1;

    sqlite3 *db = NULL;
    sqlite3_stmt *stmt = NULL;
    int rc = -1;
    sqlite3_int64 app, version, width;
    if (sqlite3_open_v2(path, &db, SQLITE_OPEN_READONLY, NULL) != SQLITE_OK ||
        !integer(db, "PRAGMA application_id", &app) || app != 1296253264 ||
        !integer(db, "PRAGMA user_version", &version) || version != 1 ||
        !integer(db, "SELECT word_bytes FROM config", &width) || (width != 4 && width != 8) ||
        (requested_width && requested_width != width)) goto done;

    const char *sql = reverse ?
        "SELECT d.y,d.m,d.d,p.n FROM players p JOIN days d ON d.id=p.day WHERE p.name=?1 ORDER BY p.day DESC" :
        "SELECT d.y,d.m,d.d,p.n FROM players p JOIN days d ON d.id=p.day WHERE p.name=?1 ORDER BY p.day";
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, NULL) != SQLITE_OK ||
        sqlite3_bind_text(stmt, 1, name, -1, SQLITE_STATIC) != SQLITE_OK) goto done;
    int step;
    while ((step = sqlite3_step(stmt)) == SQLITE_ROW) {
        const char *parts[3];
        for (int i = 0; i < 3; ++i) {
            parts[i] = (const char *)sqlite3_column_text(stmt, i);
            int bytes = sqlite3_column_bytes(stmt, i);
            if (!parts[i] || bytes <= 0 || bytes > NAME_MAX ||
                strspn(parts[i], "0123456789") != (size_t)bytes) goto done;
        }
        sqlite3_int64 n = sqlite3_column_int64(stmt, 3);
        if (sqlite3_column_type(stmt, 3) != SQLITE_INTEGER || n < 0) goto done;
        int status = visit(context, parts, (uint64_t)n, (unsigned)width);
        if (status) { rc = status > 0 ? 0 : -1; goto done; }
    }
    if (step == SQLITE_DONE) rc = 0;
done:
    sqlite3_finalize(stmt);
    sqlite3_close(db);
    if (rc) fprintf(stderr, "Could not query %s; check registry width and rebuild the index on a consistent snapshot.\n", path);
    return rc;
}
