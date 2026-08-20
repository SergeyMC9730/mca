
//          Sergei Baigerov 2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE.txt or copy at
//          https://www.boost.org/LICENSE_1_0.txt)

#include <mcoc/web.h>
#include <microhttpd.h>
#include <cJSON.h>
#include <string.h>

int _mcaProcessApiPostGlobalSearch(struct MHD_Connection *connection, const char *req, const char *body) {
    if (!body) {
        const char *err = "-1";
        return _mcaWebSendDataWithContentType(connection, (char*)err, strlen(err), "text/plain", 0);
    }

    cJSON *json = cJSON_Parse(body);
    if (!json || !cJSON_IsArray(json)) {
        if (json) {
            cJSON_Delete(json);
        }
        const char *err = "-2";
        return _mcaWebSendDataWithContentType(connection, (char*)err, strlen(err), "text/plain", 0);
    }

    

    char *json_output = cJSON_Print(json);
    cJSON_Delete(json);

    int ret = _mcaWebSendDataWithContentType(connection, json_output, strlen(json_output), "application/json", 1);
    return ret;
}