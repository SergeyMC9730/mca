
//          Sergei Baigerov 2025.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE.txt or copy at
//          https://www.boost.org/LICENSE_1_0.txt)

#include <mcoc/web.h>
#include <stdio.h>
#include <fightable/string.h>
#include <fightable/filesystem.h>
#include <string.h>

int _mcoProcessApiReq(struct MHD_Connection *connection, const char *req) {
    printf("%s\n", req);

    if (_fStringStartsWith(req, "get_record")) {
        return _mcoProcessApiGetRecord(connection, req);
    } else if (_fStringStartsWith(req, "get_logs")) {
        return _mcoProcessApiGetLogs(connection, req);
    } else if (_fStringStartsWith(req, "get_user_logs")) {
        return _mcoProcessApiGetUserLogs(connection, req);
    } else {
        static const char *error = "404 Work in Progress";
        struct MHD_Response *response = MHD_create_response_from_buffer(strlen(error), (void*)error, MHD_RESPMEM_PERSISTENT);
        int ret = MHD_queue_response(connection, MHD_HTTP_NOT_FOUND, response);
        MHD_destroy_response(response);
        return ret;
    }

    static const char *error = "404 Work in Progress";
    struct MHD_Response *response = MHD_create_response_from_buffer(strlen(error), (void*)error, MHD_RESPMEM_PERSISTENT);
    int ret = MHD_queue_response(connection, MHD_HTTP_NOT_FOUND, response);
    MHD_destroy_response(response);
    return ret;
}
