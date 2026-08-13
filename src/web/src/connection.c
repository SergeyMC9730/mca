
//          Sergei Baigerov 2025.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE.txt or copy at
//          https://www.boost.org/LICENSE_1_0.txt)

#include <mcoc/web.h>
#include <fightable/string.h>
#include <microhttpd.h>
#include <stdio.h>

enum MHD_Result _mcaMhdAnswer(void *cls, struct MHD_Connection *connection,
                            const char *url,
                            const char *method, const char *version,
                            const char *upload_data,
                            size_t *upload_data_size, void **req_cls)
{
    printf("--- %zu\n", *upload_data_size);
    if (*req_cls == NULL) {
        struct mca_post_context *con_info = malloc(sizeof(struct mca_post_context));
        con_info->str = NULL;

        if (_fStringEquals(method, "POST")) {
            printf("post alloc\n");
            // MHD_set_connection_value(connection, MHD_HEADER_KIND, "Content-Type", "text/plain");
            // MHD_set_connection_value(connection, MHD_POSTDATA_KIND, "Content-Type", "text/plain");
            con_info->postprocessor = MHD_create_post_processor(connection, 512, _mcaIteratePost, (void *)con_info);

            if (con_info->postprocessor == NULL) {
                printf("cannot create postprocessor...\n");
                free(con_info);
                return MHD_NO;
            } else {
                con_info->con_type = 1;
                *req_cls = con_info;
                printf("function end\n");
                return MHD_YES;
            }
        } else {
            con_info->con_type = 0;
            *req_cls = (void *)con_info;
        }
    }

    if (_fStringStartsWith(url, "/api/mca/v1/")) {
        if (_fStringEquals(method, "POST")) {
            struct mca_post_context *con_info = *req_cls;

            if (con_info && *upload_data_size != 0)
            {
                if (MHD_post_process (con_info->postprocessor, upload_data, *upload_data_size) != MHD_YES) {
                    *upload_data_size = 0;
                }

                printf("url: %s; ptr: %p\n", url, con_info->req_body);
            } else {
                printf("something is wrong on %s: %p %p %s\n", url, con_info, upload_data_size, upload_data);
            }
        }

        return _mcaProcessApiReq(connection, url + 12, method);
    }

    char *filepath = _fStringUrlToFile(url, "web/");
    int res = _mcaWebSendFile(connection, filepath);
    free(filepath);

    return res;
}
