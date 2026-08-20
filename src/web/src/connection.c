
//          Sergei Baigerov 2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE.txt or copy at
//          https://www.boost.org/LICENSE_1_0.txt)

#include <mcoc/web.h>
#include <fightable/string.h>
#include <microhttpd.h>
#include <stdio.h>
#include <string.h>

enum MHD_Result _mcaMhdAnswer(void *cls, struct MHD_Connection *connection,
                            const char *url,
                            const char *method, const char *version,
                            const char *upload_data,
                            size_t *upload_data_size, void **req_cls)
{
    // printf("--- %zu\n", *upload_data_size);
    if (*req_cls == NULL) {
        struct mca_post_context *con_info = malloc(sizeof(struct mca_post_context));
        con_info->str = NULL;
        memset(con_info, 0, sizeof(*con_info));

        if (_fStringEquals(method, "POST")) {
            printf("post alloc\n");
            // MHD_set_connection_value(connection, MHD_HEADER_KIND, "Content-Type", "text/plain");
            // MHD_set_connection_value(connection, MHD_POSTDATA_KIND, "Content-Type", "text/plain");
            if (_fStringStartsWith(url, "/api/mca/v1/gen_embed")) {
                con_info->con_type = CON_TYPE_RAW_POST;
                con_info->str = NULL;
            } else {
                con_info->con_type = 1;
                con_info->postprocessor = MHD_create_post_processor(connection, 512,
                                                                     _mcaIteratePost,
                                                                     con_info);
                if (!con_info->postprocessor) {
                    free(con_info);
                    return MHD_NO;
                }
            }
        } else {
            con_info->con_type = 0;
        }

        *req_cls = (void *)con_info;
        return MHD_YES;
    }

    struct mca_post_context *con_info = *req_cls;

    time_t rawtime;
    char *buffer = (char *)malloc(80);
    time(&rawtime);

    struct tm *timeinfo = localtime(&rawtime);
    strftime(buffer, 80, "%Y-%m-%d %H:%M:%S", timeinfo);

    printf("[%s] (%s) %s\n", buffer, method, url);

    free(buffer); buffer = NULL;

    if (_fStringEquals(method, "POST") && *upload_data_size > 0) {
        if (con_info->con_type == CON_TYPE_RAW_POST) {
            size_t old_len = con_info->str ? strlen(con_info->str) : 0;
            char *new_str = realloc(con_info->str, old_len + *upload_data_size + 1);

            if (!new_str) {
                free(con_info->str);
                free(con_info);
                *req_cls = NULL;
                return MHD_NO;
            }

            con_info->str = new_str;
            memcpy(con_info->str + old_len, upload_data, *upload_data_size);
            con_info->str[old_len + *upload_data_size] = '\0';
            *upload_data_size = 0;

            return MHD_YES;
        } else {
            if (MHD_post_process(con_info->postprocessor, upload_data, *upload_data_size) != MHD_YES) {
                *upload_data_size = 0;
                return MHD_NO;
            }

            *upload_data_size = 0;
            return MHD_YES;
        }
    }

    if (_fStringStartsWith(url, "/api/mca/v1/")) {
        const char *api_req = url + 12;

        if (_fStringEquals(method, "POST")) {
            return _mcaProcessApiPost(connection, api_req, con_info);
        }
        return _mcaProcessApiReq(connection, api_req, method);
    }

    char *filepath = _fStringUrlToFile(url, "web/");
    int res = _mcaWebSendFile(connection, filepath);
    free(filepath);
    return res;
}
