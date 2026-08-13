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
    if (!user_copy) {
        return MHD_NO;
    }

    int nsort = atoi(salg);
    enum mca_sort_alg sort_fn = OldestToNewest;
    switch (nsort) {
        case 0: {
            sort_fn = OldestToNewest;
            break;
        }
        case 1: {
            sort_fn = NewestToOldest;
            break;
        }
        default: {
            nsort = 1;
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
        // MONTHS
        unsigned int p2l = 0;
        snprintf(buffer, 1024, "output/%s", p1[p1i]);
        char **p2 = _fFsDirectoryList(buffer, &p2l, 0);
        for (unsigned int p2i = 0; p2i < p2l; p2i++) {
            // DAYS
            unsigned int p3l = 0;
            snprintf(buffer, 1024, "output/%s/%s", p1[p1i], p2[p2i]);
            char **p3 = _fFsDirectoryList(buffer, &p3l, 0);
            for (unsigned int p3i = 0; p3i < p3l; p3i++) {
                snprintf(buffer, 1024, "output/%s/%s/%s/actors/%s.bin", p1[p1i], p2[p2i], p3[p3i], user);
                int fid = _fFsExists(buffer, 1, 1);
                if (fid >= 0) {
                    snprintf(buffer, 1024, "output/%s/%s/%s/actors/", p1[p1i], p2[p2i], p3[p3i]);
                    unsigned int dir_n = 0;
                    char **dir_listing = _fFsDirectoryList(buffer, &dir_n, 1);

                    if (dir_n <= fid) {
                        if (dir_n != 0) {
                            for (unsigned int i = 0; i < dir_n; i++) {
                                free(dir_listing[i]);
                            }
                            free(dir_listing);
                        }
                        continue;
                    }

                    // strcpy(buffer, dir_listing[fid]);
                    snprintf(buffer, 1024, "%s", dir_listing[fid]);
                    printf("want to usedi %s (%d %d)\n", buffer, fid, dir_n);

                    for (unsigned int i = 0; i < dir_n; i++) {
                        free(dir_listing[i]);
                    }
                    free(dir_listing);

                    FILE *file_user_object = fopen(buffer, "rb");
                    if (!file_user_object) continue;

                    snprintf(buffer, 1024, "output/%s/%s/%s/listing.txt", p1[p1i], p2[p2i], p3[p3i]);
                    FILE *file_listing = fopen(buffer, "rb");
                    if (!file_listing) {
                        fclose(file_user_object);
                        continue;
                    }

                    long fptr = 0;
                    int fptr_sz = 0;

                    while (fread(&fptr, sizeof(fptr), 1, file_user_object) == 1 &&
                           fread(&fptr_sz, sizeof(fptr_sz), 1, file_user_object) == 1) {
                        if (fptr_sz <= 0 || fptr_sz >= 1024) {
                            continue;
                        }

                        fseek(file_listing, fptr, SEEK_SET);
                        size_t bytes_read = fread(search_buffer, 1, fptr_sz, file_listing);
                        if (bytes_read != (size_t)fptr_sz) {
                            break;
                        }
                        search_buffer[fptr_sz] = '\0';

                        size_t len = strlen(search_buffer);
                        if (len > 0 && search_buffer[len-1] == '\n') {
                            search_buffer[len-1] = '\0';
                        }

                        size_t address = fptr;

                        if (ri > rp2) {
                            break;
                        } else if (rp1 <= ri && ri < rp2) {
                            cJSON_AddItemToArray(js, cJSON_CreateString(search_buffer));
                            snprintf(idbuf, 1024, "%s.%s.%s_%ld", p1[p1i], p2[p2i], p3[p3i], address);
                            cJSON_AddItemToArray(js_address_lookup_table, cJSON_CreateString(idbuf));
                        }

                        ri++;
                    }

                    fclose(file_listing);
                    fclose(file_user_object);
                }
                free(p3[p3i]);
            }
            free(p3);
            free(p2[p2i]);
        }
        free(p2);
        free(p1[p1i]);
    }
    free(p1);

    free(buffer);
    free(search_buffer);
    free(idbuf);

    // Append the lookup table as the last element of the main array
    cJSON_AddItemToArray(js, js_address_lookup_table);

    char *json_output = cJSON_Print(js);
    int r = _mcaWebSendDataWithContentType(connection, json_output, strlen(json_output), "application/json", 1);

    // free(json_output);
    free(user_copy);
    cJSON_Delete(js);

    return r;
}