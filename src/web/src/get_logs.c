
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

int _mcaProcessApiGetLogs(struct MHD_Connection *connection, const char *req) {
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
        snprintf(buffer, 1024, "output/%02d/%02d/%02d/listing.txt", ny, nm, nd);
        FILE *flisting = fopen(buffer, "r");

        if (flisting) {
            cJSON *js = cJSON_CreateArray();
            cJSON *js_address_lookup_table = cJSON_CreateArray();

            char *idbuf = (char *)malloc(1024);

            int p1 = (npage - 1) * 100;
            int p2 = (npage) * 100;
            int i = 0;
            while (fgets(buffer, 1024, flisting) != NULL) {
                size_t address = ftell(flisting) - strlen(buffer);    
                
                if (i > p2) {
                    break;
                } else if (p1 <= i && i < p2) {
                    buffer[strlen(buffer) - 1] = 0;
                    cJSON_AddItemToArray(js, cJSON_CreateString(buffer));
                
                    snprintf(idbuf, 1024, "%02d.%02d.%02d_%ld", ny, nm, nd, address);
                    cJSON_AddItemToArray(js_address_lookup_table, cJSON_CreateString(idbuf));
                }
                i += 1;
            }

            fclose(flisting);
            free(buffer);
            free(idbuf);

            cJSON_AddItemToArray(js, js_address_lookup_table);

            char *json_output = cJSON_PrintUnformatted(js);
            cJSON_Delete(js);
            return _mcaWebSendDataWithContentType(connection, json_output, strlen(json_output), "application/json", 1);
        } else {
            free(buffer);
        }
    }

    return MHD_NO;
}
