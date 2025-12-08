
//          Sergei Baigerov 2025.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE.txt or copy at
//          https://www.boost.org/LICENSE_1_0.txt)

#include "fightable/string.h"
#include "rsb/rsb_array_pchar.h"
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
    long ptr;
    int sz;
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
    if (_mcoStringInList(banned, username)) return;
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

int main(int argc, char **argv) {
    if (argc < 2) {
        printf("source is not specified\n");
        return 1;
    }
    if (argc < 3) {
        printf("source provider is not specified\n");
        return 1;
    }

    FILE *fp = fopen(argv[1], "r");
    if (fp == NULL) {
        printf("cannot open %s\n", argv[1]);
        return 1;
    }

    enum mco_archiver_type archiver;
    if (strcmp(argv[2], "weechat") == 0) {
        archiver = ARCHIVER_WEECHAT;
    } else if (strcmp(argv[2], "irssi") == 0) {
        archiver = ARCHIVER_IRSSI;
    } else {
        printf("unknown archiver. available variants: weechat;irssi\n");
        fclose(fp);
        return 1;
    }

    printf("archiver type: %d\n",archiver);

    char *buffer = (char *)malloc(MCO_MAX_LINE_LENGTH);
    char *buffer2 = (char *)malloc(MCO_MAX_LINE_LENGTH);
    struct mco_chatlog_entry *entry = (struct mco_chatlog_entry *)malloc(sizeof(struct mco_chatlog_entry));

    memset(buffer, 0, MCO_MAX_LINE_LENGTH);
    memset(buffer2, 0, MCO_MAX_LINE_LENGTH);
    memset(entry, 0, sizeof(*entry));

    struct tm curday = {};
    int messages = 0;

    cJSON *cur_instance = cJSON_CreateObject();
    cJSON *cur_players = cJSON_AddArrayToObject(cur_instance, "players");
    FILE *cur_chatlog = NULL;
    rsb_array_player_entry *cur_player_entries = RSBCreateArrayplayer_entry();
    rsb_array__pchar *cur_banned_players = RSBCreateArray_pchar();
    rsb_array__pchar *cur_unbanned_players = RSBCreateArray_pchar();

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
        struct tm *time_info = localtime(&unix_timestamp);

        if (time_info != NULL) {
            if (curday.tm_mday != time_info->tm_mday) {
                printf("statistics for %d/%d/%d (d/m/y): %d messages\n", curday.tm_mday, curday.tm_mon + 1, curday.tm_year - 100, messages);

                snprintf(buffer2, MCO_MAX_LINE_LENGTH, "output/%d/%d/%d", curday.tm_year - 100, curday.tm_mon + 1, curday.tm_mday);
                _fFsDirectoryCreate(buffer2);

                snprintf(buffer2, MCO_MAX_LINE_LENGTH, "output/%d/%d/%d/actors", curday.tm_year - 100, curday.tm_mon + 1, curday.tm_mday);
                _fFsDirectoryCreate(buffer2);

                // printf("- 2\n");

                if (cur_instance) {
                    cJSON_AddNumberToObject(cur_instance, "messages", messages);
                    cJSON_AddNumberToObject(cur_instance, "tm_year", curday.tm_year - 100);
                    cJSON_AddNumberToObject(cur_instance, "tm_mon", curday.tm_mon + 1);
                    cJSON_AddNumberToObject(cur_instance, "tm_day", curday.tm_mday);
                    snprintf(buffer2, MCO_MAX_LINE_LENGTH, "output/%d/%d/%d/meta.json", curday.tm_year - 100, curday.tm_mon + 1, curday.tm_mday);
                    FILE *fp = fopen(buffer2, "w");
                    char *meta = cJSON_Print(cur_instance);
                    fputs(meta, fp);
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
                for (int i = 0; i < cur_player_entries->len; i++) {
                    struct mco_player_entry *e = cur_player_entries->objects + i;
                    // printf("closing entry for %s\n", e->username);
                    snprintf(buffer2, MCO_MAX_LINE_LENGTH, "output/%d/%d/%d/actors/%s.bin", curday.tm_year - 100, curday.tm_mon + 1, curday.tm_mday, e->username);
                    FILE *pdata = fopen(buffer2, "wb");
                    for (int j = 0; j < e->references->len; j++) {
                        struct mco_text_pointer file_ptr = e->references->objects[j];
                        fwrite(&file_ptr, sizeof(file_ptr), 1, pdata);
                    }
                    fclose(pdata);
                    free(e->username);
                    RSBDestroy_long(e->references);
                }
                // printf("- 5\n");
                RSBClearplayer_entry(cur_player_entries);

                messages = 0;
                curday = *time_info;

                snprintf(buffer2, MCO_MAX_LINE_LENGTH, "output/%d/%d/%d", curday.tm_year - 100, curday.tm_mon + 1, curday.tm_mday);
                _fFsDirectoryCreate(buffer2);

                snprintf(buffer2, MCO_MAX_LINE_LENGTH, "output/%d/%d/%d/listing.txt", curday.tm_year - 100, curday.tm_mon + 1, curday.tm_mday);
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
                            printf("unbanning %s\n", entry->sender);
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

    if (_fFsExists("output/database.json", 1)) {
        printf("preexisting database.json is available. merging data\n");
        char *old_data_raw = _fFsFileRead("output/database.json");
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

        fp = fopen("output/database.json", "w");
        char *meta = cJSON_Print(old_data);
        fputs(meta, fp);
        cJSON_free(meta);
        cJSON_Delete(old_data);
        cJSON_Delete(blist);
        _fCleanupSplittedString(cur_banned_players);
        _fCleanupSplittedString(cur_unbanned_players);
        return 0;
    }

    cJSON *global_object = cJSON_CreateObject();
    cJSON *blist = cJSON_CreateStringArray((const char *const *)cur_banned_players->objects, cur_banned_players->len);
    cJSON_AddItemReferenceToObject(global_object, "banned_players", blist);

    fp = fopen("output/database.json", "w");
    char *meta = cJSON_Print(global_object);
    fputs(meta, fp);
    cJSON_free(meta);
    cJSON_Delete(global_object);
    cJSON_Delete(blist);
    _fCleanupSplittedString(cur_banned_players);
    _fCleanupSplittedString(cur_unbanned_players);

    return 0;
}
