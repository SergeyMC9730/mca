//          Sergei Baigerov 2025.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE.txt or copy at
//          https://www.boost.org/LICENSE_1_0.txt)

#include <mcoc/web.h>
#include <fightable/filesystem.h>
#include <fightable/string.h>
#include <microhttpd.h>
#include <cJSON.h>
#include <stdio.h>
#include <string.h>

int _mcaProcessApiGetUserLogs(struct MHD_Connection *connection, const char *req) {
    const char *sname = MHD_lookup_connection_value(connection, MHD_GET_ARGUMENT_KIND, "name");
    const char *spage = MHD_lookup_connection_value(connection, MHD_GET_ARGUMENT_KIND, "page");
    const char *salg =  MHD_lookup_connection_value(connection, MHD_GET_ARGUMENT_KIND, "sort");

    if (!sname) {
        return MHD_NO;
    }
    if (!spage) {
        spage = "1";
    }

    int npage = atoi(spage);
    if (npage <= 0) npage = 1;

    char *user_copy = strdup(sname);
    _fStringLowercase(user_copy);
    if (!user_copy) {
        return MHD_NO;
    }

    int nsort = atoi(salg);
    enum mca_sort_alg sort_fn = OldestToNewest;
    enum mca_sort_alg sort_fn2 = OldestToNewest;
    switch (nsort) {
        case 0: {
            sort_fn = OldestToNewest;
            break;
        }
        case 1: {
            sort_fn = NewestToOldest;
            sort_fn2 = NewestToOldest;
            break;
        }
        case 2: {
            sort_fn = LastDayToPrev;
            sort_fn2 = NewestToOldest;
            break;
        }
        default: {
            nsort = 0;
            break;
        }
    }

    printf("%s %d\n", salg, nsort);

    _fStringReplaceAscii(user_copy, '.', '_');
    _fStringReplaceAscii(user_copy, '/', '_');
    _fStringReplaceAscii(user_copy, '\\', '_');

    char *buffer = (char*)malloc(1024);
    char *search_buffer = (char*)malloc(1024);
    char *idbuf = (char*)malloc(1024);

    if (!buffer || !search_buffer || !idbuf) {
        free(buffer);
        free(search_buffer);
        free(idbuf);
        free(user_copy);
        return MHD_NO;
    }

    memset(buffer, 0, 1024);
    memset(search_buffer, 0, 1024);
    memset(idbuf, 0, 1024);

    const char *user = user_copy;

    cJSON *js = cJSON_CreateArray();
    cJSON *js_address_lookup_table = cJSON_CreateArray();

    int rp1 = (npage - 1) * 100;
    int rp2 = npage * 100;
    int ri = 0;

    // YEARS
    unsigned int p1l = 0;
    char **p1 = _fFsDirectoryList("output", &p1l, 0);
    for (unsigned int p1i = 0; p1i < p1l; p1i++) {
        char *V_YEAR = (sort_fn2 == NewestToOldest) ? p1[p1l - p1i - 1] : p1[p1i];
        // MONTHS
        unsigned int p2l = 0;
        snprintf(buffer, 1024, "output/%s", V_YEAR);
        char **p2 = _fFsDirectoryList(buffer, &p2l, 0);
        for (unsigned int p2i = 0; p2i < p2l; p2i++) {
            char *V_MONTH = (sort_fn2 == NewestToOldest) ? p2[p2l - p2i - 1] : p2[p2i];
            // DAYS
            unsigned int p3l = 0;
            snprintf(buffer, 1024, "output/%s/%s", V_YEAR, V_MONTH);
            char **p3 = _fFsDirectoryList(buffer, &p3l, 0);
            for (unsigned int p3i = 0; p3i < p3l; p3i++) {
                char *V_DAY = (sort_fn2 == NewestToOldest) ? p3[p3l - p3i - 1] : p3[p3i];
                snprintf(buffer, 1024, "output/%s/%s/%s/actor_registry.bin", V_YEAR, V_MONTH, V_DAY);
                FILE *ar_fp = fopen(buffer, "rb");
                if (ar_fp == NULL) {
                    printf("WARNING: could not find %s\n", buffer);
                    free(V_DAY);
                    continue;
                }
                // printf("%s\n", buffer);
                char *ar_username = (char *)malloc(128);
                unsigned char ar_close_reason = 0;
                while (1) {
                    if (fread(ar_username, 128, 1, ar_fp) != 1) {
                        // printf("1\n");
                        break;
                    }
                    // fseek(ar_fp, 128, SEEK_CUR);
                    unsigned int ar_messages_sent = 0;
                    if (fread(&ar_messages_sent, sizeof(unsigned int), 1, ar_fp) != 1) {
                        // printf("2\n");
                        break;
                    }
                    // printf("%s %s ==? %s ; %d\n", buffer, ar_username, user, ar_messages_sent);
                    if (strcmp(ar_username, user) == 0) {
                        snprintf(buffer, 1024, "output/%s/%s/%s/listing.txt", V_YEAR, V_MONTH, V_DAY);
                        FILE *file_listing = fopen(buffer, "rb");
                        if (!file_listing) {
                            fclose(ar_fp);
                            ar_fp = NULL;
                            ar_close_reason = 1;
                            break;
                        }

                        struct mco_text_pointer ar_pointer = {};

                        long last_pos = ftell(ar_fp);

                        for (unsigned int ar_i = 0; ar_i < ar_messages_sent; ar_i++) {
                            if (sort_fn == NewestToOldest) {
                                fseek(ar_fp, 
                                    last_pos + ar_messages_sent * sizeof(struct mco_text_pointer)
                                    -
                                    (ar_i + 1) * sizeof(struct mco_text_pointer), 
                                    SEEK_SET
                                );
                            }
                            
                            fread(&ar_pointer, sizeof(ar_pointer), 1, ar_fp);
                            fseek(file_listing, ar_pointer.ptr, SEEK_SET);
                            size_t bytes_read = fread(search_buffer, 1, ar_pointer.sz, file_listing);
                            if (bytes_read != ar_pointer.sz) {
                                break;
                            }
                            search_buffer[ar_pointer.sz] = '\0';

                            size_t len = strlen(search_buffer);
                            if (len > 0 && search_buffer[len-1] == '\n') {
                                search_buffer[len-1] = '\0';
                            }

                            size_t address = ar_pointer.ptr;

                            if (ri > rp2) {
                                break;
                            } else if (rp1 <= ri && ri < rp2) {
                                cJSON_AddItemToArray(js, cJSON_CreateString(search_buffer));
                                snprintf(idbuf, 1024, "%s.%s.%s_%ld", V_YEAR, V_MONTH, V_DAY, address);
                                cJSON_AddItemToArray(js_address_lookup_table, cJSON_CreateString(idbuf));
                            }

                            ri++;
                        }

                        fclose(file_listing);
                        break;
                    } else {
                        fseek(ar_fp, ar_messages_sent * sizeof(struct mco_text_pointer), SEEK_CUR);
                    }
                }
                if (ar_fp) {
                    fclose(ar_fp);
                }
                if (ar_username) {
                    free(ar_username);
                }

                free(V_DAY);
            }
            free(p3);
            free(V_MONTH);
        }
        free(p2);
        free(V_YEAR);
    }
    free(p1);

    free(buffer);
    free(search_buffer);
    free(idbuf);

    // Append the lookup table as the last element of the main array
    cJSON_AddItemToArray(js, js_address_lookup_table);

    char *json_output = cJSON_PrintUnformatted(js);
    int r = _mcaWebSendDataWithContentType(connection, json_output, strlen(json_output), "application/json", 1);

    // free(json_output);
    free(user_copy);
    cJSON_Delete(js);

    return r;
}