
#include "cJSON.h"
#include "rsb/rsb_array_pchar.h"
#include <sys/types.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <microhttpd.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <fightable/string.h>
#include <fightable/filesystem.h>

#define PORT 8888

int _mcoWebSendDataWithContentType(struct MHD_Connection *connection, char *data, size_t data_size, const char *content_type, unsigned char data_allocated) {
    struct MHD_Response *response = MHD_create_response_from_buffer(data_size, data, (data_allocated) ? MHD_RESPMEM_MUST_FREE : MHD_RESPMEM_PERSISTENT);
    MHD_add_response_header(response, MHD_HTTP_HEADER_CONTENT_TYPE, content_type);
    int ret = MHD_queue_response(connection, MHD_HTTP_OK, response);
    MHD_destroy_response(response);
    return ret;
}

int _mcoWebSendFile(struct MHD_Connection *connection, const char *path) {
    FILE *fp = fopen(path, "rb");

    if (!fp) {
        static const char *error = "404 Not Found";
        struct MHD_Response *response = MHD_create_response_from_buffer(strlen(error), (void*)error, MHD_RESPMEM_PERSISTENT);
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

    return _mcoWebSendDataWithContentType(connection, buffer, file_size, content_type, 1);
}

int _mcoProcessApiReq(struct MHD_Connection *connection, const char *req) {
    printf("%s\n", req);

    if (_fStringStartsWith(req, "get_record")) {
        // rsb_array__pchar *obj = _fSplitString(req, '/');

        char *dir_buffer = (char *)malloc(1024);
        snprintf(dir_buffer, 1024, "output%s", req + 10);

        char *buffer = (char *)malloc(1024);
        memset(buffer, 0, 1024);

        strlcat(buffer, "[", 1024);

        unsigned int p1l = 0;
        char **p1 = _fFsDirectoryList(dir_buffer, &p1l, 0);
        for (unsigned int p1i = 0; p1i < p1l; p1i++) {
            char *tmp = strdup(buffer);
            snprintf(buffer, 1024, "%s%s", tmp, p1[p1i]);
            if (p1i + 1 < p1l) {
                strlcat(buffer, ",", 1024);
            }
            free(tmp);
        }

        strlcat(buffer, "]", 1024);

        int ret = _mcoWebSendDataWithContentType(connection, buffer, strlen(buffer), "application/json", 1);
        free(dir_buffer);
        return ret;
    } else if (_fStringStartsWith(req, "get_logs")) {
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

enum MHD_Result answer_to_connection (void *cls, struct MHD_Connection *connection,
                            const char *url,
                            const char *method, const char *version,
                            const char *upload_data,
                            size_t *upload_data_size, void **req_cls)
{
    if (_fStringStartsWith(url, "/api/mca/v1/")) {
        return _mcoProcessApiReq(connection, url + 12);
    }

    char *filepath = _fStringUrlToFile(url, "web/");
    int res = _mcoWebSendFile(connection, filepath);
    free(filepath);

    return res;
}

int main() {
    struct MHD_Daemon *daemon;
    daemon = MHD_start_daemon (MHD_USE_INTERNAL_POLLING_THREAD, PORT, NULL, NULL, &answer_to_connection, NULL, MHD_OPTION_END);
    if (NULL == daemon) return 1;
    getchar();
    MHD_stop_daemon (daemon);
    return 0;
}
