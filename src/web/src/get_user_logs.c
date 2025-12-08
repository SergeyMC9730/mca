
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

int _mcoProcessApiGetUserLogs(struct MHD_Connection *connection, const char *req) {
    const char *sname = MHD_lookup_connection_value(connection, MHD_GET_ARGUMENT_KIND, "name");
    const char *spage = MHD_lookup_connection_value(connection, MHD_GET_ARGUMENT_KIND, "page");

    if (!sname) {
        return MHD_NO;
    }
    if (!spage) {
        spage = "1";
    }

    int npage = atoi(spage);
    if (npage <= 0) npage = 1;

    _fStringReplaceAscii((char*)sname, '.', '_');
    _fStringReplaceAscii((char*)sname, '/', '_');
    _fStringReplaceAscii((char*)sname, '\\', '_');

    char *buffer = (char*)malloc(1024);
    char *search_buffer = (char *)malloc(1024);
    memset(search_buffer, 0, 1024);
    memset(buffer, 0, 1024);

    const char *user = sname;

    cJSON *js = cJSON_CreateArray();

    ///  cJSON_AddItemToArray(js, cJSON_CreateString(search_buffer));

    int rp1 = (npage - 1) * 100;
    int rp2 = (npage) * 100;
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
                // printf("3: %s\n", buffer);
                if (_fFsExists(buffer, 1)) {
                    FILE *file_user_object = fopen(buffer, "rb");
                    snprintf(buffer, 1024, "output/%s/%s/%s/listing.txt", p1[p1i], p2[p2i], p3[p3i]);
                    FILE *file_listing = fopen(buffer, "rb");

                    long fptr = 0;
                    int  fptr_sz = 0;

                    while (fread(&fptr, sizeof(fptr), 1, file_user_object) && fread(&fptr_sz, sizeof(fptr_sz), 1, file_user_object)) {
                        fseek(file_listing, fptr, SEEK_SET);
                        fread(search_buffer, fptr_sz, 1, file_listing);
                        search_buffer[strlen(search_buffer) - 1] = 0;

                        if (ri > rp2) {
                            break;
                        } else if (rp1 <= ri && ri < rp2) {
                            cJSON_AddItemToArray(js, cJSON_CreateString(search_buffer));
                        }
                        memset(search_buffer, 0, strlen(search_buffer));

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

    char *json_output = cJSON_Print(js);
    return _mcoWebSendDataWithContentType(connection, json_output, strlen(json_output), "application/json", 1);
}
