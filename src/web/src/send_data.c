
//          Sergei Baigerov 2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE.txt or copy at
//          https://www.boost.org/LICENSE_1_0.txt)

#include <mcoc/web.h>
#include <stdlib.h>
#include <stdio.h>
#include <fightable/string.h>
#include <string.h>

int _mcaWebSendDataWithContentType(struct MHD_Connection *connection, char *data, size_t data_size, const char *content_type, unsigned char data_allocated) {
    struct MHD_Response *response = MHD_create_response_from_buffer(data_size, data, (data_allocated) ? MHD_RESPMEM_MUST_FREE : MHD_RESPMEM_PERSISTENT);
    if (!response) {
        if (data_allocated) free(data);
        return MHD_NO;
    }
    MHD_add_response_header(response, MHD_HTTP_HEADER_CONTENT_TYPE, content_type);
    int ret = MHD_queue_response(connection, MHD_HTTP_OK, response);
    MHD_destroy_response(response);
    return ret;
}

int _mcaWebSendFile(struct MHD_Connection *connection, const char *path) {
    FILE *fp = fopen(path, "rb");

    if (!fp) {
        static const char *error = "404 Not Found";
        struct MHD_Response *response = MHD_create_response_from_buffer(strlen(error), (void*)error, MHD_RESPMEM_PERSISTENT);
        if (!response) {
            return MHD_NO;
        }
        int ret = MHD_queue_response(connection, MHD_HTTP_NOT_FOUND, response);
        MHD_destroy_response(response);
        return ret;
    }

    const char *content_type = "text/plain";
    unsigned char content_type_binary = 0;

    if (_fStringEndsWith(path, ".json")) {
        content_type = "application/json";
    } else if (_fStringEndsWith(path, ".zip")) {
        content_type = "application/zip";
        content_type_binary = 1;
    } else if (_fStringEndsWith(path, ".mp4")) {
        content_type = "application/mp4";
        content_type_binary = 1;
    } else if (_fStringEndsWith(path, ".png")) {
        content_type = "image/png";
        content_type_binary = 1;
    } else if (_fStringEndsWith(path, ".html")) {
        content_type = "text/html";
    } else if (_fStringEndsWith(path, ".mp3")) {
        content_type = "audio/mpeg";
        content_type_binary = 1;
    } else if (_fStringEndsWith(path, ".css")) {
        content_type = "text/css";
    } else if (_fStringEndsWith(path, ".js")) {
        content_type = "text/javascript";
    }

    fseek(fp, 0, SEEK_END);
    long file_size = ftell(fp);
    rewind(fp);

    char *buffer = (char*)malloc(file_size + 1);
    fread(buffer, 1, file_size, fp);
    fclose(fp);
    if (!content_type_binary) {
        buffer[file_size] = 0;
    }

    return _mcaWebSendDataWithContentType(connection, buffer, file_size, content_type, 1);
}
