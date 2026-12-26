
//          Sergei Baigerov 2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE.txt or copy at
//          https://www.boost.org/LICENSE_1_0.txt)

#include <mcoc/web.h>
#include <stdlib.h>
#include <stdio.h>
#include <fightable/string.h>
#include <string.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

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
    int fd = open(path, O_RDONLY);

    if (fd < 0) {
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

    if (_fStringEndsWith(path, ".json")) {
        content_type = "application/json";
    } else if (_fStringEndsWith(path, ".zip")) {
        content_type = "application/zip";
    } else if (_fStringEndsWith(path, ".mp4")) {
        content_type = "application/mp4";
    } else if (_fStringEndsWith(path, ".png")) {
        content_type = "image/png";
    } else if (_fStringEndsWith(path, ".html")) {
        content_type = "text/html";
    } else if (_fStringEndsWith(path, ".mp3")) {
        content_type = "audio/mpeg";
    } else if (_fStringEndsWith(path, ".css")) {
        content_type = "text/css";
    } else if (_fStringEndsWith(path, ".js")) {
        content_type = "text/javascript";
    }

    struct stat st;
    if (fstat(fd, &st) || !S_ISREG(st.st_mode)) { close(fd); return MHD_NO; }
    struct MHD_Response *response = MHD_create_response_from_fd64((uint64_t)st.st_size, fd);
    if (!response) { close(fd); return MHD_NO; }
    MHD_add_response_header(response, MHD_HTTP_HEADER_CONTENT_TYPE, content_type);
    int ret = MHD_queue_response(connection, MHD_HTTP_OK, response);
    MHD_destroy_response(response); /* The response owns fd. */
    return ret;
}
