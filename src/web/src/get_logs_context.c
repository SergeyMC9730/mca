
//          Sergei Baigerov 2025.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE.txt or copy at
//          https://www.boost.org/LICENSE_1_0.txt)

#include <mcoc/web.h>
#include <fightable/filesystem.h>
#include <fightable/string.h>
#include <cJSON.h>
#include <stdio.h>
#include <string.h>
#include <math.h>

int _mcaProcessApiGetLogsContext(struct MHD_Connection *connection, const char *req) {
    const char *mid = MHD_lookup_connection_value(connection, MHD_GET_ARGUMENT_KIND, "mid");

    if (!mid || !_mcaMessageIdCorrect(mid)) {
        printf("invalid %s\n", mid);
        return _mcaWebSendDataWithContentType(connection, "-1", strlen("-1"), "text/plain", 0);
    }

    rsb_array__pchar *r1 = _fSplitString(mid, '_');
    rsb_array__pchar *r2 = _fSplitString(r1->objects[0], '.');

    char *sy = r2->objects[0];
    char *sm = r2->objects[1];
    char *sd = r2->objects[2];
    unsigned int msg_ptr = atoi(r1->objects[1]);

    if (sy && sm && sd) {
        int ny = atoi(sy);
        int nm = atoi(sm);
        int nd = atoi(sd);
        int npage = 1;

        if (npage <= 0) npage = 1;

        char *buffer = (char *)malloc(1024);
        snprintf(buffer, 1024, "output/%02d/%02d/%02d/listing.txt", ny, nm, nd);
        printf("trying to open %s\n", buffer);
        FILE *flisting = fopen(buffer, "r");

        if (flisting) {
            char *idbuf = (char *)malloc(1024);

            int p1 = (npage - 1) * 100;
            int p2 = (npage) * 100;
            int i = 0;

            unsigned char found = 0;

            while (fgets(buffer, 1024, flisting) != NULL) {
                size_t address = ftell(flisting) - strlen(buffer);    
                
                if (address == msg_ptr) {
                    found = 1;
                    printf("found %s\n", buffer);
                    npage = ceil((double)i / 100);
                    break;
                }

                i++;
            }

            fclose(flisting);
            free(buffer);
            free(idbuf);

            if (found) {
                char *buffer2 = (char *)malloc(128);
                snprintf(buffer2, 127, "%d", npage);
                return _mcaWebSendDataWithContentType(connection, buffer2, strlen(buffer2), "text/plain", 1);
            }
        } else {
            free(buffer);
        }
    }

    return _mcaWebSendDataWithContentType(connection, "-1", strlen("-1"), "text/plain", 0);
}
