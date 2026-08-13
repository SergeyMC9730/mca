
//          Sergei Baigerov 2025.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE.txt or copy at
//          https://www.boost.org/LICENSE_1_0.txt)

#include <stdlib.h>
#include <stdio.h>
#include <fightable/filesystem.h>
#include <cJSON.h>
#include <string.h>

enum mco_search_type {
    SearchSeen = 0,
    SearchMessages
};

int main(int argc, char **argv) {
    if (argc < 2) {
        printf("username is not specified\n");
        return 1;
    } else if (argc < 3) {
        printf("search type not specified (seen;messages)\n");
        return 1;
    }

    enum mco_search_type search_mode;
    char *search_buffer = (char *)malloc(1024);
    memset(search_buffer, 0, 1024);

    if (strcmp(argv[2], "seen") == 0) {
        search_mode = SearchSeen;
    } else if (strcmp(argv[2], "messages") == 0) {
        search_mode = SearchMessages;
    } else {
        printf("unknown mode. use seen;messages\n");
        return 1;
    }

    // printf("getting info for %s\n", argv[1]);

    char *buffer = (char*)malloc(1024);
    const char *user = argv[1];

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
                if (_fFsExists(buffer, 1, 0)) {
                    if (search_mode == SearchSeen) {
                        printf("%s was seen on %s/%s/%s (d/m/yy)\n", user, p3[p3i], p2[p2i], p1[p1i]);
                    } else {
                        FILE *file_user_object = fopen(buffer, "rb");
                        snprintf(buffer, 1024, "output/%s/%s/%s/listing.txt", p1[p1i], p2[p2i], p3[p3i]);
                        FILE *file_listing = fopen(buffer, "rb");

                        long fptr = 0;
                        int  fptr_sz = 0;

                        while (fread(&fptr, sizeof(fptr), 1, file_user_object) && fread(&fptr_sz, sizeof(fptr_sz), 1, file_user_object)) {
                            fseek(file_listing, fptr, SEEK_SET);
                            fread(search_buffer, fptr_sz, 1, file_listing);
                            search_buffer[strlen(search_buffer) - 1] = 0;

                            printf("%s\n", search_buffer);
                            memset(search_buffer, 0, strlen(search_buffer));
                        }

                        fclose(file_listing);
                        fclose(file_user_object);
                    }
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
}
