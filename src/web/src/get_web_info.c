
//          Sergei Baigerov 2025.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE.txt or copy at
//          https://www.boost.org/LICENSE_1_0.txt)

#include <mcoc/web.h>
#include <microhttpd.h>
#include <cJSON.h>
#include <string.h>

int _mcaProcessApiGetWebInfo(struct MHD_Connection *connection, const char *req) {
    cJSON *js = cJSON_CreateObject();

    cJSON_AddStringToObject(js, "api_version", MCA_WEB_VERSION);
    cJSON_AddNumberToObject(js, "api_version_id", MCA_WEB_VERSION_ID);

    char *json_output = cJSON_PrintUnformatted(js);
    cJSON_Delete(js);
    return _mcaWebSendDataWithContentType(connection, json_output, strlen(json_output), "application/json", 1);
}
