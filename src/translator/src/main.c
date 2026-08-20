
//          Sergei Baigerov 2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE.txt or copy at
//          https://www.boost.org/LICENSE_1_0.txt)

#include <fightable/string.h>
#include <rsb/rsb_array_pchar.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <mcoc/mcoc.h>
#include <rsb/rsb_array_gen.h>
#include <fightable/filesystem.h>
#include <cJSON.h>

unsigned char _mcoPlayerInArray(cJSON *array, const char *pl) {
    cJSON *element;
    cJSON_ArrayForEach(element, array) {
        if (cJSON_IsString(element)) {
            const char *string = cJSON_GetStringValue(element);
            if (!strcmp(string, pl)) return 1;
        }
    }
    return 0;
}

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
        RSBPopElementAtIndex_pchar(banned, id);
    }
}

char *__current_dest = "output";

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

    char *buffer = (char *)malloc(MCO_MAX_LINE_LENGTH);
    char *buffer2 = (char *)malloc(MCO_MAX_LINE_LENGTH);
    struct mco_chatlog_entry *entry = (struct mco_chatlog_entry *)malloc(sizeof(struct mco_chatlog_entry));
    entry->enable_dst = dst;

    memset(buffer, 0, MCO_MAX_LINE_LENGTH);
    memset(buffer2, 0, MCO_MAX_LINE_LENGTH);
    memset(entry, 0, sizeof(*entry));

    entry->timezone_offset = timezone_offset;

    struct tm curday = {};
    int messages = 0;

    cJSON *cur_instance = cJSON_CreateObject();
    cJSON *cur_players = cJSON_AddArrayToObject(cur_instance, "players");
    FILE *cur_chatlog = NULL;
    rsb_array_player_entry *cur_player_entries = RSBCreateArrayplayer_entry();
    rsb_array__pchar *cur_banned_players = RSBCreateArray_pchar();
    rsb_array__pchar *cur_unbanned_players = RSBCreateArray_pchar();

    int messages_skipped = 0;

    while (fgets(buffer, MCO_MAX_LINE_LENGTH, fp) != NULL) {
        size_t len = strlen(buffer);
        if (!len) continue;

        if (buffer[len - 1] == '\n') {
            buffer[len - 1] = 0;
        }

        if (!_mcoParseChatlogEntry(buffer, entry, archiver)) {
            continue;
        }

        _mcoFixUsername(entry->sender);

        // if (entry->type != MESSAGE_TYPE_UNKNOWN) {
        //     printf("%d %ld %s %s\n", entry->type, entry->timestamp, entry->sender, entry->content);
        //     continue;
        // }
        // continue;

        // printf("- 1\n");

        time_t unix_timestamp = entry->timestamp;

        if (usp) {
            if (!_mcoTimestampInPeriods(unix_timestamp, periods, periods_sz)) {
                messages_skipped++;
                continue;
            }
        }

        struct tm *time_info = gmtime(&unix_timestamp);

        if (time_info != NULL) {
            if (curday.tm_mday != time_info->tm_mday) {
                printf("%s: statistics for %02d/%02d/%02d (d/m/y): %d messages (usp=%d; dst=%d)\n", path, curday.tm_mday, curday.tm_mon + 1, curday.tm_year - 100, messages, (int)usp, (int)dst);

                snprintf(buffer2, MCO_MAX_LINE_LENGTH, "%s/%02d/%02d/%02d", __current_dest, curday.tm_year - 100, curday.tm_mon + 1, curday.tm_mday);
                _fFsDirectoryCreate(buffer2);

                snprintf(buffer2, MCO_MAX_LINE_LENGTH, "%s/%02d/%02d/%02d/actors", __current_dest, curday.tm_year - 100, curday.tm_mon + 1, curday.tm_mday);
                _fFsDirectoryCreate(buffer2);

                // printf("- 2\n");

                if (cur_instance) {
                    cJSON_AddNumberToObject(cur_instance, "messages", messages);
                    cJSON_AddNumberToObject(cur_instance, "tm_year", curday.tm_year - 100);
                    cJSON_AddNumberToObject(cur_instance, "tm_mon", curday.tm_mon + 1);
                    cJSON_AddNumberToObject(cur_instance, "tm_day", curday.tm_mday);
                    snprintf(buffer2, MCO_MAX_LINE_LENGTH, "%s/%02d/%02d/%02d/meta.json", __current_dest, curday.tm_year - 100, curday.tm_mon + 1, curday.tm_mday);
                    FILE *fp = fopen(buffer2, "w");
                    char *meta = cJSON_PrintUnformatted(cur_instance);
                    fputs(meta, fp);
                    fclose(fp);
                    cJSON_free(meta);
                    cJSON_Delete(cur_instance);
                    cur_instance = cJSON_CreateObject();
                    cur_players = cJSON_AddArrayToObject(cur_instance, "players");
                }
                // printf("- 3\n");
                if (cur_chatlog) {
                    fclose(cur_chatlog);
                }
                // printf("- 4\n");
                snprintf(buffer2, MCO_MAX_LINE_LENGTH, "%s/%02d/%02d/%02d/actor_registry.bin", __current_dest, curday.tm_year - 100, curday.tm_mon + 1, curday.tm_mday);
                FILE *prdata = fopen(buffer2, "wb");
                char *prdata_buf1 = (char*)malloc(128);
                for (int i = 0; i < cur_player_entries->len; i++) {
                    struct mco_player_entry *e = cur_player_entries->objects + i;
                    _fStringLowercase(e->username);
                    memset(prdata_buf1, 0, 128);
                    strncpy(prdata_buf1, e->username, 127);
                    fwrite(prdata_buf1, 128, 1, prdata);
                    fwrite(&e->references->len, sizeof(e->references->len), 1, prdata);
                    
                    for (unsigned int j = 0; j < e->references->len; j++) {
                        struct mco_text_pointer file_ptr = e->references->objects[j];
                        fwrite(&file_ptr, sizeof(file_ptr), 1, prdata);
                    }
                    free(e->username);
                    RSBDestroy_long(e->references);
                }
                fclose(prdata);
                free(prdata_buf1);
                // for (int i = 0; i < cur_player_entries->len; i++) {
                //     struct mco_player_entry *e = cur_player_entries->objects + i;
                    
                //     // printf("closing entry for %s\n", e->username);
                //     snprintf(buffer2, MCO_MAX_LINE_LENGTH, "%s/%d/%d/%d/actors/%s.bin", __current_dest, curday.tm_year - 100, curday.tm_mon + 1, curday.tm_mday, e->username);
                //     FILE *pdata = fopen(buffer2, "wb");
                //     for (int j = 0; j < e->references->len; j++) {
                //         struct mco_text_pointer file_ptr = e->references->objects[j];
                //         fwrite(&file_ptr, sizeof(file_ptr), 1, pdata);
                //     }
                //     fclose(pdata);
                //     free(e->username);
                //     RSBDestroy_long(e->references);
                // }
                // printf("- 5\n");
                RSBClearplayer_entry(cur_player_entries);

                messages = 0;
                curday = *time_info;

                snprintf(buffer2, MCO_MAX_LINE_LENGTH, "%s/%02d/%02d/%02d", __current_dest,  curday.tm_year - 100, curday.tm_mon + 1, curday.tm_mday);
                _fFsDirectoryCreate(buffer2);

                snprintf(buffer2, MCO_MAX_LINE_LENGTH, "%s/%02d/%02d/%02d/listing.txt", __current_dest, curday.tm_year - 100, curday.tm_mon + 1, curday.tm_mday);
                cur_chatlog = fopen(buffer2, "w");

                // printf("- 6\n");
            } else {
                if (entry->type == MESSAGE_TYPE_UNKNOWN) continue;

                messages++;

                if (!_mcoPlayerInArray(cur_players, entry->sender)) {
                    // printf("adding %s to the player list\n", entry->sender);
                    cJSON_AddItemToArray(cur_players, cJSON_CreateString(entry->sender));
                }
                struct mco_player_entry *e = _mcoGetPlayerEntry(cur_player_entries, entry->sender);
                if (!e) {
                    struct mco_player_entry new_entry = {};
                    new_entry.username = strdup(entry->sender);
                    new_entry.references = RSBCreateArray_long();
                    RSBAddElementplayer_entry(cur_player_entries, new_entry);
                    e = _mcoGetPlayerEntry(cur_player_entries, entry->sender);
                }

                struct mco_text_pointer fptr = {};
                fptr.ptr = ftell(cur_chatlog);

                switch (entry->type) {
                    case MESSAGE_TYPE_STANDARD: {
                        fptr.sz = fprintf(cur_chatlog, "S %s %ld %s\n", entry->sender, unix_timestamp, entry->content);
                        break;
                    }
                    case MESSAGE_TYPE_SERVER_EVENT: {
                        fptr.sz = fprintf(cur_chatlog, "E %s %ld %s\n", entry->sender, unix_timestamp, entry->content);

                        if (_fStringStartsWith(entry->content, "was hit with the banhammer")) {
                            _mcoAddPlayerToBannedList(cur_banned_players, entry->sender);
                            _mcoRemovePlayerFromBannedList(cur_unbanned_players, entry->sender);
                            // printf("banning %s\n", entry->sender);
                        } else if (_fStringStartsWith(entry->content, "has been unbanned")) {
                            _mcoRemovePlayerFromBannedList(cur_banned_players, entry->sender);
                            printf("%s: unbanning %s\n", path, entry->sender);
                            _mcoAddPlayerToBannedList(cur_unbanned_players, entry->sender);
                        }   

                        break;
                    }
                    default: {}
                }

                RSBAddElement_long(e->references, fptr);
            }
        }
    }

    fclose(fp);

    free(buffer);
    free(buffer2);
    free(entry);
    RSBDestroyplayer_entry(cur_player_entries);

    char *database_path = (char *)malloc(1024);
    snprintf(database_path, 1024, "%s/database.json", __current_dest);

    if (_fFsExists(database_path, 1, 0)) {
        printf("%s: preexisting database.json is available. merging data\n", path);
        char *old_data_raw = _fFsFileRead(database_path);
        cJSON *old_data = cJSON_Parse(old_data_raw);

        cJSON *bpl = cJSON_GetObjectItem(old_data, "banned_players");
        cJSON *global_object = cJSON_CreateObject();

        cJSON *blist = cJSON_CreateArray();
        cJSON *b;
        cJSON_ArrayForEach(b, bpl) {
            char *string = cJSON_GetStringValue(b);
            if (!_mcoStringInList(cur_unbanned_players, string)) {
                cJSON_AddItemReferenceToArray(blist, cJSON_CreateString(string));
            }
        }
        for (int i = 0; i < cur_banned_players->len; i++) {
            cJSON_AddItemReferenceToArray(blist, cJSON_CreateString(cur_banned_players->objects[i]));
        }

        cJSON_DeleteItemFromObject(old_data, "banned_players");
        cJSON_AddItemReferenceToObject(old_data, "banned_players", blist);

        fp = fopen(database_path, "w");
        char *meta = cJSON_PrintUnformatted(old_data);
        fputs(meta, fp);
        cJSON_free(meta);
        cJSON_Delete(old_data);
        cJSON_Delete(blist);
        _fCleanupSplittedString(cur_banned_players);
        _fCleanupSplittedString(cur_unbanned_players);
        free(database_path);
        fclose(fp);
        return 0;
    }

    printf("%s: creating %s\n", path, database_path);

    cJSON *global_object = cJSON_CreateObject();
    cJSON *blist = cJSON_CreateStringArray((const char *const *)cur_banned_players->objects, cur_banned_players->len);
    cJSON_AddItemReferenceToObject(global_object, "banned_players", blist);

    fp = fopen(database_path, "w");
    char *meta = cJSON_PrintUnformatted(global_object);
    fputs(meta, fp);
    cJSON_free(meta);
    cJSON_Delete(global_object);
    cJSON_Delete(blist);
    _fCleanupSplittedString(cur_banned_players);
    _fCleanupSplittedString(cur_unbanned_players);
    free(database_path);
    fclose(fp);

    printf("%s: %d messages were skipped\n", path, messages_skipped);

    return 0;
}

int process_logmap(const char *path) {
    FILE *fp = fopen(path, "r");
    if (fp == NULL) {
        printf("cannot open \"%s\"\n", path);
        return 1;
    }

    fseek(fp, 0, SEEK_END);
    size_t sz = ftell(fp);
    rewind(fp);
    
    char *buffer = (char*)malloc(sz * sizeof(char));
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
    printf("log map: destination: %s\n", destination);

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
            printf("log map: invalid format. root.mapping[%ld] should be an object\n", i);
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
            printf("log map: not found: root.mapping[%ld].file\n", i);
            cJSON_Delete(map);
            return 1;
        } else {
            if (!cJSON_IsString(file_obj)) {
                printf("log map: invalid format. root.mapping[%ld].file should be a string\n", i);
                cJSON_Delete(map);
                return 1;
            }
            file = cJSON_GetStringValue(file_obj);
        }
        if (!format_obj) {
            printf("log map: not found: root.mapping[%ld].format\n", i);
            cJSON_Delete(map);
            return 1;
        } else {
            if (!cJSON_IsString(format_obj)) {
                printf("log map: invalid format. root.mapping[%ld].file should be a string\n", i);
                cJSON_Delete(map);
                return 1;
            }
            format = cJSON_GetStringValue(format_obj);
        }
        if (periods_obj) {
            if (!cJSON_IsArray(periods_obj)) {
                printf("log map: invalid format. root.mapping[%ld].periods should be an array\n", i);
                cJSON_Delete(map);
                return 1;
            }

            periods_sz = cJSON_GetArraySize(periods_obj);
            periods = (struct mca_period*)malloc(periods_sz * sizeof(struct mca_period));

            size_t j = 0;
            cJSON *period_el;
            cJSON_ArrayForEach(period_el, periods_obj) {
                if (!cJSON_IsString(period_el)) {
                    printf("log map: invalid format. root.mapping[%ld].periods[%ld] should be a string\n", i, j);
                    cJSON_Delete(map);
                    free(periods);
                    return 1;
                }

                char *pstring = cJSON_GetStringValue(period_el);
                periods[j] = _mcoGenPeriod(pstring);

                if (periods[j].month <= 0 || periods[j].year < 2009) {
                    printf("log map: root.mapping[%ld].periods[%ld]: invalid date %d.%d\n", i, j, periods[j].month, periods[j].year);
                    cJSON_Delete(map);
                    free(periods);
                    return 1;
                }
                printf("log map: root.mapping[%ld].periods[%ld]: date %d.%d\n", i, j, periods[j].month, periods[j].year);
            
                j++;
            }
        }

        if (timezone_obj) {
            if (!cJSON_IsNumber(timezone_obj)) {
                printf("log map: invalid format. root.mapping[%ld].timezone should be a number\n", i);
                cJSON_Delete(map);
                if (periods) free(periods);
                return 1;
            }

            timezone = (int)cJSON_GetNumberValue(timezone_obj);
        }

        if (dst_obj) {
            if (!cJSON_IsBool(dst_obj)) {
                printf("log map: invalid format. root.mapping[%ld].dst should be a boolean\n", i);
                cJSON_Delete(map);
                if (periods) free(periods);
                return 1;
            }

            use_dst = (unsigned char)cJSON_IsTrue(dst_obj);
        }

        printf("log map: root.mapping[%ld]: %s %s %d %d\n", i, file, format, timezone, (int)use_dst);
        
        __current_dest = (destination) ? destination : "output";
        if (process_logfile(file, format, timezone, periods, periods_sz, use_dst) == 1) {
            printf("log map: root.mapping[%ld]: failed\n", i);
            cJSON_Delete(map);
            if (periods) free(periods);
            return 1;
        }
        if (periods) free(periods);

        i++;
    }

    return 0;
}

int main(int argc, char **argv) {
    int timezone_offset = 0;

    if (argc < 2) {
        printf("source is not specified\n");
        return 1;
    }
    if (argc < 3) {
        if (strstr(argv[1], "log_map") && strstr(argv[1], ".json")) {
            printf("seems, that log mapping was provided. trying to parse it\n");
            return process_logmap(argv[1]);
        } else {
            printf("source provider is not specified\n");
            return 1;
        }
    }
    if (argc < 4) {
        printf("timezone offset is not specified; guessing it is '0' (0 hours from GMT)\n");
    } else {
        timezone_offset = atoi(argv[3]);
        char p = '+';
        if (timezone_offset < 0) p = '\0';
        printf("timezone: GMT%c%d\n", p, timezone_offset);
    }

    return process_logfile(argv[1], argv[2], timezone_offset, NULL, 0, 0);
}
