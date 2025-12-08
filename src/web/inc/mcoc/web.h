
//          Sergei Baigerov 2025.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE.txt or copy at
//          https://www.boost.org/LICENSE_1_0.txt)

#pragma once

#include <microhttpd.h>
#include <stdint.h>

int _mcoWebSendDataWithContentType(struct MHD_Connection *connection, char *data, size_t data_size, const char *content_type, unsigned char data_allocated);
int _mcoWebSendFile(struct MHD_Connection *connection, const char *path);

int _mcoProcessApiGetLogs(struct MHD_Connection *connection, const char *req);
int _mcoProcessApiGetRecord(struct MHD_Connection *connection, const char *req);
int _mcoProcessApiGetUserLogs(struct MHD_Connection *connection, const char *req);

int _mcoProcessApiReq(struct MHD_Connection *connection, const char *req);

enum MHD_Result _mcoMhdAnswer(void *cls, struct MHD_Connection *connection,
                            const char *url,
                            const char *method, const char *version,
                            const char *upload_data,
                            size_t *upload_data_size, void **req_cls);

int main();
