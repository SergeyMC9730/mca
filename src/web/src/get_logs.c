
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

int _mcoProcessApiGetLogs(struct MHD_Connection *connection, const char *req) {
    const char *sy = MHD_lookup_connection_value(connection, MHD_GET_ARGUMENT_KIND, "y");
    const char *sm = MHD_lookup_connection_value(connection, MHD_GET_ARGUMENT_KIND, "m");
    const char *sd = MHD_lookup_connection_value(connection, MHD_GET_ARGUMENT_KIND, "d");
    const char *spage = MHD_lookup_connection_value(connection, MHD_GET_ARGUMENT_KIND, "page");

    if (sy && sm && sd) {
        if (!spage) spage = "1";

        int ny = atoi(sy);
        int nm = atoi(sm);
        int nd = atoi(sd);
        int npage = atoi(spage);

        if (npage <= 0) npage = 1;

        char *buffer = (char *)malloc(1024);
        snprintf(buffer, 1024, "output/%d/%d/%d/listing.txt", ny, nm, nd);
        FILE *flisting = fopen(buffer, "r");

        if (flisting) {
            cJSON *js = cJSON_CreateArray();

            int p1 = (npage - 1) * 100;
            int p2 = (npage) * 100;
            int i = 0;
            while (fgets(buffer, 1024, flisting) != NULL) {
                if (i > p2) {
                    break;
                } else if (p1 <= i && i < p2) {
                    buffer[strlen(buffer) - 1] = 0;
                    cJSON_AddItemToArray(js, cJSON_CreateString(buffer));
                }
                i += 1;
            }

            fclose(flisting);
            free(buffer);

            char *json_output = cJSON_Print(js);
            return _mcoWebSendDataWithContentType(connection, json_output, strlen(json_output), "application/json", 1);
        } else {
            free(buffer);
        }
    }

    return MHD_NO;
}
