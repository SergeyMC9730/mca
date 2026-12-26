
//          Sergei Baigerov 2026.
// Distributed under the Boost Software License, Version 1.0.
#define _XOPEN_SOURCE 700
//    (See accompanying file LICENSE.txt or copy at
//          https://www.boost.org/LICENSE_1_0.txt)

#include <fightable/string.h>
#include <rsb/rsb_array_pchar.h>
#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
#include <inttypes.h>
#include <limits.h>
#include <unistd.h>
#include <string.h>

#include <mcoc/mcoc.h>
#include <rsb/rsb_array_gen.h>
#include <fightable/filesystem.h>
#include <cJSON.h>

#pragma pack(push, 1)
struct mco_text_pointer {
    unsigned long ptr;
    size_t sz;
};
#pragma pack(pop)

RSB_ARRAY_FULL_GEN(struct mco_text_pointer, _long);

struct mco_player_entry {
    char *username;
    rsb_array__long *references;
};

RSB_ARRAY_FULL_GEN(struct mco_player_entry, player_entry);

struct mco_player_entry *_mcoGetPlayerEntry(rsb_array_player_entry *entries, const char *username) {
    if (!entries || !username) return NULL;

    for (int i = 0; i < entries->len; i++) {
        struct mco_player_entry *e = entries->objects + i;
        if (e->username && strcmp(e->username, username) == 0) {
            // printf("n%s %s\n", username, e->username);
            return e;
        }
    }

    return NULL;
}

void _mcoFixUsername(char *username) {
    for (int i = 0; i < strlen(username); i++) {
        if (username[i] == '/' || username[i] == '\\') username[i] = '-';
    }
}

unsigned char _mcoStringInList(rsb_array__pchar *l, char *req) {
    for (int i = 0; i < l->len; i++) {
        if (strcmp(l->objects[i], req) == 0) return 1;
    }
    return 0;
}

void _mcoAddPlayerToBannedList(rsb_array__pchar *banned, const char *username) {
    if (_mcoStringInList(banned, (char*)username)) return;
    RSBAddElement_pchar(banned, strdup(username));
}
void _mcoRemovePlayerFromBannedList(rsb_array__pchar *banned, const char *username) {
    int id = -1;
    for (int i = 0; i < banned->len; i++) {
        if (strcmp(banned->objects[i], username) == 0) {
            id = i;
            break;
        }
    }

    if (id != -1) {
        free(banned->objects[id]);
        RSBPopElementAtIndex_pchar(banned, id);
    }
}

static void free_player_list(rsb_array__pchar *list) {
    for (unsigned int i = 0; i < list->len; i++) free(list->objects[i]);
    RSBDestroy_pchar(list);
}

char *__current_dest = "output";

static int record_logfile_offset(cJSON *db, const char *path, off_t offset) {
    if (!db || !cJSON_IsObject(db) || offset < 0) return 0;
    char canonical[PATH_MAX];
    const char *key = realpath(path, canonical) ? canonical : path;
    cJSON *logfiles = cJSON_GetObjectItemCaseSensitive(db, "logfiles");
    if (logfiles && !cJSON_IsObject(logfiles)) return 0;
    if (!logfiles) {
        logfiles = cJSON_CreateObject();
        if (!logfiles || !cJSON_AddItemToObject(db, "logfiles", logfiles)) {
            cJSON_Delete(logfiles);
            return 0;
        }
    }
    cJSON *position = cJSON_GetObjectItemCaseSensitive(logfiles, key);
    if (position && cJSON_IsNumber(position)) {
        cJSON_SetNumberValue(position, (double)offset);
        return 1;
    }
    if (position) cJSON_DeleteItemFromObjectCaseSensitive(logfiles, key);
    position = cJSON_CreateNumber((double)offset);
    if (!position) return 0;
    if (!cJSON_AddItemToObject(logfiles, key, position)) {
        cJSON_Delete(position);
        return 0;
    }
    return 1;
}

struct archive_day {
    struct tm date;
    FILE *listing;
    int messages;
    rsb_array_player_entry *entries;
};

static int day_path(char *buf, const struct archive_day *day, const char *suffix) {
    int n = snprintf(buf, MCO_MAX_LINE_LENGTH, "%s/%02d/%02d/%02d%s", __current_dest,
        day->date.tm_year - 100, day->date.tm_mon + 1, day->date.tm_mday, suffix);
    return n >= 0 && n < MCO_MAX_LINE_LENGTH;
}

static int open_day(struct archive_day *day, struct tm date) {
    char path[MCO_MAX_LINE_LENGTH];
    day->date = date;
    day->messages = 0;
    if (!day_path(path, day, "/actors")) return 0;
    /* Invalidate before the first write. Build indexes only on quiescent snapshots. */
    char index[MCO_MAX_LINE_LENGTH];
    int n = snprintf(index, sizeof(index), "%s/players.sqlite3", __current_dest);
    if (n < 0 || (size_t)n >= sizeof(index) || (unlink(index) && errno != ENOENT)) return 0;
    _fFsDirectoryCreate(path);
    if (!day_path(path, day, "/listing.txt")) return 0;
    day->listing = fopen(path, "w");
    return day->listing != NULL;
}

static int write_json(const char *path, cJSON *object) {
    char *text = cJSON_PrintUnformatted(object);
    if (!text) return 0;
    FILE *out = fopen(path, "w");
    int ok = out && fputs(text, out) != EOF;
    if (out && fclose(out) != 0) ok = 0;
    cJSON_free(text);
    return ok;
}

static int finish_day(struct archive_day *day, const char *source, int usp, int dst) {
    char path[MCO_MAX_LINE_LENGTH];
    int ok = !ferror(day->listing);
    if (fclose(day->listing) != 0) ok = 0;
    day->listing = NULL;
    cJSON *meta = cJSON_CreateObject();
    cJSON *players = cJSON_AddArrayToObject(meta, "players");
    FILE *registry = day_path(path, day, "/actor_registry.bin") ? fopen(path, "wb") : NULL;
    if (!registry || !players) ok = 0;
    for (unsigned int i = 0; i < day->entries->len; i++) {
        struct mco_player_entry *e = day->entries->objects + i;
        if (ok) {
            cJSON_AddItemToArray(players, cJSON_CreateString(e->username));
            char name[128] = {0};
            _fStringLowercase(e->username);
            strncpy(name, e->username, sizeof(name) - 1);
            unsigned int count = e->references->len;
            ok = fwrite(name, sizeof(name), 1, registry) == 1 &&
                fwrite(&count, sizeof(count), 1, registry) == 1 &&
                fwrite(e->references->objects, sizeof(struct mco_text_pointer), count, registry) == count;
        }
        free(e->username);
        RSBDestroy_long(e->references);
    }
    if (registry && fclose(registry) != 0) ok = 0;
    RSBClearplayer_entry(day->entries);
    if (ok) {
        cJSON_AddNumberToObject(meta, "messages", day->messages);
        cJSON_AddNumberToObject(meta, "tm_year", day->date.tm_year - 100);
        cJSON_AddNumberToObject(meta, "tm_mon", day->date.tm_mon + 1);
        cJSON_AddNumberToObject(meta, "tm_day", day->date.tm_mday);
        ok = day_path(path, day, "/meta.json") && write_json(path, meta);
    }
    cJSON_Delete(meta);
    if (ok) printf("%s: statistics for %02d/%02d/%02d (d/m/y): %d messages (usp=%d; dst=%d)\n",
        source, day->date.tm_mday, day->date.tm_mon + 1, day->date.tm_year - 100, day->messages, usp, dst);
    return ok;
}

int process_logfile(const char *path, const char *provider, int timezone_offset, struct mca_period *periods, size_t periods_sz, unsigned char dst) {
    unsigned char usp = periods && periods_sz != 0;
    
    FILE *fp = fopen(path, "r");
    if (fp == NULL) {
        printf("%s: cannot open \"%s\"\n", path, path);
        return 1;
    }

    enum mco_archiver_type archiver;
    if (strcmp(provider, "weechat") == 0) {
        archiver = ARCHIVER_WEECHAT;
    } else if (strcmp(provider, "irssi") == 0) {
        archiver = ARCHIVER_IRSSI;
    } else if (strcmp(provider, "znc") == 0) {
        archiver = ARCHIVER_ZNC;
    } else if (strcmp(provider, "znc-b") == 0) {
        archiver = ARCHIVER_ZNC_B;
    } else {
        printf("%s: unknown archiver. available variants: weechat; irssi; znc; znc-b\n", path);
        fclose(fp);
        return 1;
    }

    printf("%s: archiver type: %d\n", path, archiver);

    char buffer[MCO_MAX_LINE_LENGTH];
    struct mco_chatlog_entry entry = {.timezone_offset = timezone_offset, .enable_dst = dst};
    struct archive_day day = {.entries = RSBCreateArrayplayer_entry()};
    int ok = 1;
    rsb_array__pchar *cur_banned_players = RSBCreateArray_pchar();
    rsb_array__pchar *cur_unbanned_players = RSBCreateArray_pchar();

    int messages_skipped = 0;

    while (fgets(buffer, MCO_MAX_LINE_LENGTH, fp) != NULL) {
        size_t len = strlen(buffer);
        if (!len) continue;

        if (buffer[len - 1] == '\n') {
            buffer[len - 1] = 0;
        }

        if (!_mcoParseChatlogEntry(buffer, &entry, archiver) || entry.type == MESSAGE_TYPE_UNKNOWN) continue;
        _mcoFixUsername(entry.sender);
        time_t unix_timestamp = entry.timestamp;

        if (usp) {
            if (!_mcoTimestampInPeriods(unix_timestamp, periods, periods_sz)) {
                messages_skipped++;
                continue;
            }
        }

        struct tm *time_info = gmtime(&unix_timestamp);

        if (!time_info) continue;
        struct tm date = *time_info;
        if (day.listing && (day.date.tm_year != date.tm_year || day.date.tm_yday != date.tm_yday)) {
            if (!finish_day(&day, path, usp, dst)) {
                ok = 0;
                break;
            }
        }
        if (!day.listing && !open_day(&day, date)) {
            ok = 0;
            break;
        }
        day.messages++;
        struct mco_player_entry *e = _mcoGetPlayerEntry(day.entries, entry.sender);
        if (!e) {
            struct mco_player_entry new_entry = {};
            new_entry.username = strdup(entry.sender);
            new_entry.references = RSBCreateArray_long();
            e = RSBAddElementplayer_entry(day.entries, new_entry);
        }

        struct mco_text_pointer fptr = {};
        fptr.ptr = ftell(day.listing);

        switch (entry.type) {
            case MESSAGE_TYPE_STANDARD: {
                fptr.sz = fprintf(day.listing, "S %s %" PRIdMAX " %s\n", entry.sender, (intmax_t)unix_timestamp, entry.content);
                break;
            }
            case MESSAGE_TYPE_SERVER_EVENT: {
                fptr.sz = fprintf(day.listing, "E %s %" PRIdMAX " %s\n", entry.sender, (intmax_t)unix_timestamp, entry.content);

                if (_fStringStartsWith(entry.content, "was hit with the banhammer")) {
                    _mcoAddPlayerToBannedList(cur_banned_players, entry.sender);
                    _mcoRemovePlayerFromBannedList(cur_unbanned_players, entry.sender);
                    // printf("banning %s\n", entry.sender);
                } else if (_fStringStartsWith(entry.content, "has been unbanned")) {
                    _mcoRemovePlayerFromBannedList(cur_banned_players, entry.sender);
                    printf("%s: unbanning %s\n", path, entry.sender);
                    _mcoAddPlayerToBannedList(cur_unbanned_players, entry.sender);
                }

                break;
            }
            default: {}
        }

        RSBAddElement_long(e->references, fptr);
    }

    off_t last_read = ftello(fp);
    if (ferror(fp) || last_read < 0) ok = 0;
    fclose(fp);
    if (day.listing && !finish_day(&day, path, usp, dst)) ok = 0;
    RSBDestroyplayer_entry(day.entries);
    if (!ok) {
        fprintf(stderr, "%s: could not complete daily archive\n", path);
        free_player_list(cur_banned_players);
        free_player_list(cur_unbanned_players);
        return 1;
    }

    // An empty or fully filtered input has no day directory to create the root.
    _fFsDirectoryCreate(__current_dest);
    char database_path[MCO_MAX_LINE_LENGTH];
    snprintf(database_path, sizeof(database_path), "%s/database.json", __current_dest);
    cJSON *global_object;
    if (_fFsExists(database_path, 1, 0)) {
        printf("%s: preexisting database.json is available. merging data\n", path);
        char *old_data_raw = _fFsFileRead(database_path);
        global_object = cJSON_Parse(old_data_raw);
        free(old_data_raw);
        cJSON *blist = cJSON_CreateArray();
        cJSON *b;
        cJSON_ArrayForEach(b, cJSON_GetObjectItem(global_object, "banned_players")) {
            char *string = cJSON_GetStringValue(b);
            if (string && !_mcoStringInList(cur_unbanned_players, string)) {
                cJSON_AddItemToArray(blist, cJSON_CreateString(string));
            }
        }
        for (unsigned int i = 0; i < cur_banned_players->len; i++) {
            cJSON_AddItemToArray(blist, cJSON_CreateString(cur_banned_players->objects[i]));
        }
        cJSON_DeleteItemFromObject(global_object, "banned_players");
        if (!cJSON_AddItemToObject(global_object, "banned_players", blist)) {
            cJSON_Delete(blist);
            ok = 0;
        }
    } else {
        printf("%s: creating %s\n", path, database_path);
        global_object = cJSON_CreateObject();
        cJSON *blist = cur_banned_players->len ?
            cJSON_CreateStringArray((const char *const *)cur_banned_players->objects, cur_banned_players->len) :
            cJSON_CreateArray();
        if (!cJSON_AddItemToObject(global_object, "banned_players", blist)) {
            cJSON_Delete(blist);
            ok = 0;
        }
    }
    ok = ok && record_logfile_offset(global_object, path, last_read);
    ok = ok && write_json(database_path, global_object);
    cJSON_Delete(global_object);
    free_player_list(cur_banned_players);
    free_player_list(cur_unbanned_players);
    if (!ok) {
        fprintf(stderr, "%s: could not write %s\n", path, database_path);
        return 1;
    }

    printf("%s: %d messages were skipped\n", path, messages_skipped);

    return 0;
}

int process_logmap(const char *path, const char *output_override) {
    FILE *fp = fopen(path, "r");
    if (fp == NULL) {
        printf("cannot open \"%s\"\n", path);
        return 1;
    }

    fseek(fp, 0, SEEK_END);
    size_t sz = ftell(fp);
    rewind(fp);
    
    char *buffer = (char*)malloc(sz + 1);
    memset(buffer, 0, sz * sizeof(char));
    fread(buffer, 1, sz, fp);
    buffer[sz] = 0;
    printf("log map: read complete\n");

    fclose(fp);

    cJSON *map = cJSON_Parse(buffer);
    free(buffer);
    printf("log map: parse complete\n");

    if (!cJSON_IsObject(map)) {
        printf("log map: invalid format. root should be an object\n");
        cJSON_Delete(map);
        return 1;
    }

    char *destination = "output";
    if (cJSON_HasObjectItem(map, "destination")) {
        cJSON *destination_obj = cJSON_GetObjectItem(map, "destination");
        if (cJSON_IsString(destination_obj)) {
            destination = cJSON_GetStringValue(destination_obj);
        } else {
            printf("log map: invalid format. root.destination should be a string\n");
            cJSON_Delete(map);
            return 1;
        }
    }
    if (!destination || !*destination) {
        printf("log map: invalid format. root.destination should be a non-empty string\n");
        cJSON_Delete(map);
        return 1;
    }
    const char *effective_destination = output_override ? output_override : destination;
    printf("log map: destination: %s\n", effective_destination);

    if (!cJSON_HasObjectItem(map, "mapping")) {
        printf("log map: no mappings available\n");
        cJSON_Delete(map);
        return 1;
    }

    cJSON *mappings_obj = cJSON_GetObjectItem(map, "mapping");
    if (!cJSON_IsArray(mappings_obj)) {
        printf("log map: invalid format. root.mapping should be an array\n");
        cJSON_Delete(map);
        return 1;
    }

    size_t i = 0;
    cJSON *mapping_el;
    cJSON_ArrayForEach(mapping_el, mappings_obj) {
        if (!cJSON_IsObject(mapping_el)) {
            printf("log map: invalid format. root.mapping[%zu] should be an object\n", i);
            cJSON_Delete(map);
            return 1;
        }

        char *file = NULL;
        char *format = NULL;
        struct mca_period *periods = NULL;
        size_t periods_sz = 0;
        int timezone = 0;
        unsigned char use_dst = 0;

        cJSON *file_obj = cJSON_GetObjectItem(mapping_el, "file");
        cJSON *format_obj = cJSON_GetObjectItem(mapping_el, "format");
        cJSON *periods_obj = cJSON_GetObjectItem(mapping_el, "periods");
        cJSON *timezone_obj = cJSON_GetObjectItem(mapping_el, "timezone");
        cJSON *dst_obj = cJSON_GetObjectItem(mapping_el, "dst");

        if (!file_obj) {
            printf("log map: not found: root.mapping[%zu].file\n", i);
            cJSON_Delete(map);
            return 1;
        } else {
            if (!cJSON_IsString(file_obj)) {
                printf("log map: invalid format. root.mapping[%zu].file should be a string\n", i);
                cJSON_Delete(map);
                return 1;
            }
            file = cJSON_GetStringValue(file_obj);
        }
        if (!format_obj) {
            printf("log map: not found: root.mapping[%zu].format\n", i);
            cJSON_Delete(map);
            return 1;
        } else {
            if (!cJSON_IsString(format_obj)) {
                printf("log map: invalid format. root.mapping[%zu].file should be a string\n", i);
                cJSON_Delete(map);
                return 1;
            }
            format = cJSON_GetStringValue(format_obj);
        }
        if (periods_obj) {
            if (!cJSON_IsArray(periods_obj)) {
                printf("log map: invalid format. root.mapping[%zu].periods should be an array\n", i);
                cJSON_Delete(map);
                return 1;
            }

            periods_sz = cJSON_GetArraySize(periods_obj);
            periods = (struct mca_period*)malloc(periods_sz * sizeof(struct mca_period));

            size_t j = 0;
            cJSON *period_el;
            cJSON_ArrayForEach(period_el, periods_obj) {
                if (!cJSON_IsString(period_el)) {
                    printf("log map: invalid format. root.mapping[%zu].periods[%zu] should be a string\n", i, j);
                    cJSON_Delete(map);
                    free(periods);
                    return 1;
                }

                char *pstring = cJSON_GetStringValue(period_el);
                periods[j] = _mcoGenPeriod(pstring);

                if (periods[j].month <= 0 || periods[j].year < 2009) {
                    printf("log map: root.mapping[%zu].periods[%zu]: invalid date %d.%d\n", i, j, periods[j].month, periods[j].year);
                    cJSON_Delete(map);
                    free(periods);
                    return 1;
                }
                printf("log map: root.mapping[%zu].periods[%zu]: date %d.%d\n", i, j, periods[j].month, periods[j].year);
            
                j++;
            }
        }

        if (timezone_obj) {
            if (!cJSON_IsNumber(timezone_obj)) {
                printf("log map: invalid format. root.mapping[%zu].timezone should be a number\n", i);
                cJSON_Delete(map);
                if (periods) free(periods);
                return 1;
            }

            timezone = (int)cJSON_GetNumberValue(timezone_obj);
        }

        if (dst_obj) {
            if (!cJSON_IsBool(dst_obj)) {
                printf("log map: invalid format. root.mapping[%zu].dst should be a boolean\n", i);
                cJSON_Delete(map);
                if (periods) free(periods);
                return 1;
            }

            use_dst = (unsigned char)cJSON_IsTrue(dst_obj);
        }

        printf("log map: root.mapping[%zu]: %s %s %d %d\n", i, file, format, timezone, (int)use_dst);
        
        __current_dest = (char *)effective_destination;
        if (process_logfile(file, format, timezone, periods, periods_sz, use_dst) == 1) {
            printf("log map: root.mapping[%zu]: failed\n", i);
            cJSON_Delete(map);
            if (periods) free(periods);
            return 1;
        }
        if (periods) free(periods);

        i++;
    }

    __current_dest = "output";
    cJSON_Delete(map);
    return 0;
}

static void usage(FILE *out) {
    fprintf(out,
        "usage: mca-translator [OPTIONS] LOGFILE FORMAT [TIMEZONE [OUTPUT_DIR]]\n"
        "       mca-translator [OPTIONS] LOG_MAP [OUTPUT_DIR]\n"
        "\n"
        "Converts an IRC log into the day-partitioned archive. FORMAT is one of weechat,\n"
        "irssi, znc, or znc-b. TIMEZONE is the source timezone offset in hours\n"
        "(-24..24, default 0). OUTPUT_DIR defaults to ./output.\n"
        "\n"
        "LOG_MAP is a JSON mapping file; its destination can be overridden by OUTPUT_DIR.\n"
        "\n"
        "Options:\n"
        "  -o, --output DIR   archive output directory (alternative to OUTPUT_DIR)\n"
        "  -t, --timezone H   source timezone offset in hours\n"
        "  -d, --dst          apply the IRC daylight-saving adjustment\n"
        "  -m, --map FILE     import from a JSON mapping file\n"
        "  -h, --help         show this help\n");
}

static int parse_int(const char *text, long min, long max, long *out) {
    char *end = NULL;
    errno = 0;
    long value = strtol(text, &end, 10);
    if (errno || end == text || *end || value < min || value > max) return -1;
    *out = value;
    return 0;
}

static int has_json_suffix(const char *path) {
    size_t len = strlen(path);
    return len >= 5 && strcmp(path + len - 5, ".json") == 0;
}

static int is_map_path(const char *path) {
    return has_json_suffix(path) ||
        (strstr(path, "log_map") && strstr(path, ".json"));
}

static int valid_format(const char *format) {
    return !strcmp(format, "weechat") || !strcmp(format, "irssi") ||
        !strcmp(format, "znc") || !strcmp(format, "znc-b");
}

static int check_output_dir(const char *output) {
    if (!output || !*output) {
        fprintf(stderr, "output directory must not be empty\n");
        return -1;
    }
    /* Longest archive path adds "/YY/MM/DD/listing.txt" (21 bytes plus NUL). */
    if (strlen(output) >= MCO_MAX_LINE_LENGTH - 21) {
        fprintf(stderr, "output directory path is too long\n");
        return -1;
    }
    return 0;
}

int main(int argc, char **argv) {
    const char *map_path = NULL;
    const char *logfile = NULL;
    const char *format = NULL;
    const char *timezone_text = NULL;
    const char *output = NULL;
    const char *positionals[5];
    int npositionals = 0;
    int end_options = 0;
    int timezone_option = 0;
    int dst = 0;

    if (argc < 2) {
        usage(stderr);
        return 2;
    }

    for (int i = 1; i < argc; ++i) {
        const char *arg = argv[i];
        if (!end_options && !strcmp(arg, "--")) {
            end_options = 1;
            continue;
        }
        if (!end_options && arg[0] == '-' && arg[1] != '\0' &&
                !(arg[1] >= '0' && arg[1] <= '9')) {
            if (!strcmp(arg, "--help") || !strcmp(arg, "-h")) {
                usage(stdout);
                return 0;
            }
            if (!strcmp(arg, "--dst") || !strcmp(arg, "-d")) {
                dst = 1;
                continue;
            }
            if (!strcmp(arg, "--output") || !strcmp(arg, "-o")) {
                if (i + 1 >= argc) {
                    fprintf(stderr, "%s requires a directory\n", arg);
                    usage(stderr);
                    return 2;
                }
                if (output) {
                    fprintf(stderr, "output directory specified more than once\n");
                    usage(stderr);
                    return 2;
                }
                output = argv[++i];
                continue;
            }
            if (!strncmp(arg, "--output=", 9)) {
                if (output) {
                    fprintf(stderr, "output directory specified more than once\n");
                    usage(stderr);
                    return 2;
                }
                output = arg + 9;
                continue;
            }
            if (!strcmp(arg, "--timezone") || !strcmp(arg, "-t")) {
                if (i + 1 >= argc) {
                    fprintf(stderr, "%s requires an integer\n", arg);
                    usage(stderr);
                    return 2;
                }
                if (timezone_option) {
                    fprintf(stderr, "timezone specified more than once\n");
                    usage(stderr);
                    return 2;
                }
                timezone_text = argv[++i];
                timezone_option = 1;
                continue;
            }
            if (!strncmp(arg, "--timezone=", 11)) {
                if (timezone_option) {
                    fprintf(stderr, "timezone specified more than once\n");
                    usage(stderr);
                    return 2;
                }
                timezone_text = arg + 11;
                timezone_option = 1;
                continue;
            }
            if (!strcmp(arg, "--map") || !strcmp(arg, "-m")) {
                if (i + 1 >= argc) {
                    fprintf(stderr, "%s requires a file\n", arg);
                    usage(stderr);
                    return 2;
                }
                if (map_path) {
                    fprintf(stderr, "log map specified more than once\n");
                    usage(stderr);
                    return 2;
                }
                map_path = argv[++i];
                continue;
            }
            if (!strncmp(arg, "--map=", 6)) {
                if (map_path) {
                    fprintf(stderr, "log map specified more than once\n");
                    usage(stderr);
                    return 2;
                }
                map_path = arg + 6;
                continue;
            }
            fprintf(stderr, "unknown option: %s\n", arg);
            usage(stderr);
            return 2;
        }
        if (npositionals >= (int)(sizeof(positionals) / sizeof(positionals[0]))) {
            fprintf(stderr, "too many arguments\n");
            usage(stderr);
            return 2;
        }
        positionals[npositionals++] = arg;
    }

    if (!map_path && npositionals > 0 && is_map_path(positionals[0])) {
        map_path = positionals[0];
        if (npositionals > 2) {
            fprintf(stderr, "too many arguments for log map\n");
            usage(stderr);
            return 2;
        }
        if (npositionals == 2) {
            if (output) {
                fprintf(stderr, "output directory specified more than once\n");
                usage(stderr);
                return 2;
            }
            output = positionals[1];
        }
    } else if (map_path) {
        if (npositionals > 1) {
            fprintf(stderr, "too many arguments for log map\n");
            usage(stderr);
            return 2;
        }
        if (npositionals == 1) {
            if (output) {
                fprintf(stderr, "output directory specified more than once\n");
                usage(stderr);
                return 2;
            }
            output = positionals[0];
        }
    }

    if (map_path) {
        if (!map_path || !*map_path) {
            fprintf(stderr, "log map file must not be empty\n");
            usage(stderr);
            return 2;
        }
        if (timezone_text || dst) {
            fprintf(stderr, "timezone and dst options are only valid for a single logfile\n");
            usage(stderr);
            return 2;
        }
        if (output && check_output_dir(output) != 0) return 2;
        return process_logmap(map_path, output);
    }

    if (npositionals < 2) {
        fprintf(stderr, "logfile and format are required\n");
        usage(stderr);
        return 2;
    }
    if (npositionals > 4) {
        fprintf(stderr, "too many arguments\n");
        usage(stderr);
        return 2;
    }
    logfile = positionals[0];
    format = positionals[1];
    if (npositionals >= 3) {
        if (timezone_option) {
            fprintf(stderr, "timezone specified more than once\n");
            usage(stderr);
            return 2;
        }
        timezone_text = positionals[2];
    }
    if (npositionals == 4) {
        if (output) {
            fprintf(stderr, "output directory specified more than once\n");
            usage(stderr);
            return 2;
        }
        output = positionals[3];
    }
    if (!valid_format(format)) {
        fprintf(stderr, "unknown format: %s (expected weechat, irssi, znc, or znc-b)\n", format);
        usage(stderr);
        return 2;
    }
    if (output && check_output_dir(output) != 0) return 2;
    long timezone_offset = 0;
    if (timezone_text && parse_int(timezone_text, -24, 24, &timezone_offset) != 0) {
        fprintf(stderr, "invalid timezone: %s (expected integer -24..24)\n", timezone_text);
        usage(stderr);
        return 2;
    }

    printf("timezone: GMT%c%ld\n", timezone_offset < 0 ? '-' : '+',
        timezone_offset < 0 ? -timezone_offset : timezone_offset);
    if (output) __current_dest = (char *)output;
    return process_logfile(logfile, format, (int)timezone_offset, NULL, 0, dst);
}
