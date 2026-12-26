
//          Sergei Baigerov 2025.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE.txt or copy at
//          https://www.boost.org/LICENSE_1_0.txt)

#include <mcoc/web.h>
#include <stdio.h>
#include <fightable/string.h>
#include <fightable/filesystem.h>
#include <string.h>

int _mcaProcessApiReq(struct MHD_Connection *connection, const char *req, const char *method) {
    // printf("%s\n", req);

    if (_fStringStartsWith(req, "get_record")) {
        return _mcaProcessApiGetRecord(connection, req);
    } else if (_fStringStartsWith(req, "get_logs")) {
        return _mcaProcessApiGetLogs(connection, req);
    } else if (_fStringStartsWith(req, "get_user_logs")) {
        return _mcaProcessApiGetUserLogs(connection, req);
    } else if (_fStringStartsWith(req, "get_web_info")) {
        return _mcaProcessApiGetWebInfo(connection, req);
    } else if (_fStringStartsWith(req, "get_search_status")) {
        return _mcaProcessApiGetSearchStatus(connection, req);
    } else if (_fStringStartsWith(req, "get_embed")) {
        return _mcaProcessApiGetEmbed(connection, req);
    } else if (_fStringStartsWith(req, "get_context")) {
        return _mcaProcessApiGetLogsContext(connection, req);
    } else if (_fStringStartsWith(req, "get_live_info")) {
        return _mcaProcessApiGetLiveInfo(connection, req);
    } else if (_fStringStartsWith(req, "get_updates")) {
        return _mcaProcessApiGetUpdates(connection, req);
    }
    else {
        static const char *error = "404 Not Found";
        struct MHD_Response *response = MHD_create_response_from_buffer(strlen(error), (void*)error, MHD_RESPMEM_PERSISTENT);
        int ret = MHD_queue_response(connection, MHD_HTTP_NOT_FOUND, response);
        MHD_destroy_response(response);
        return ret;
    }

    static const char *error = "404 Not Found";
    struct MHD_Response *response = MHD_create_response_from_buffer(strlen(error), (void*)error, MHD_RESPMEM_PERSISTENT);
    int ret = MHD_queue_response(connection, MHD_HTTP_NOT_FOUND, response);
    MHD_destroy_response(response);
    return ret;
}
