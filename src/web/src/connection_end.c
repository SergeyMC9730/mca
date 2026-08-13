
//          Sergei Baigerov 2025.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE.txt or copy at
//          https://www.boost.org/LICENSE_1_0.txt)

#include <mcoc/web.h>
#include <stdio.h>
#include <stdlib.h>

void _mcaRequestCompleted(void *cls, struct MHD_Connection *connection,
                        void **req_cls, enum MHD_RequestTerminationCode toe)
{
    struct mca_post_context *con_info = *req_cls;

    if (NULL == con_info) return;

    if (con_info->con_type == 1) {
        printf("i do post cleanup\n");
        MHD_destroy_post_processor (con_info->postprocessor);
        if (con_info->str) free(con_info->str);
    }

    printf("i do default cleanup\n");

    free (con_info);
    *req_cls = NULL;
}
