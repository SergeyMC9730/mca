
//          Sergei Baigerov 2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE.txt or copy at
//          https://www.boost.org/LICENSE_1_0.txt)

#include "fightable/string.h"
#include "rsb/rsb_array_pchar.h"
#include <mcoc/web.h>
#include <microhttpd.h>
#include <cJSON.h>
#include <stdio.h>
#include <string.h>
#include <fightable/filesystem.h>

int _mcaProcessApiGetEmbed(struct MHD_Connection *connection, const char *req) {
    const char *uuid_orig = MHD_lookup_connection_value(connection, MHD_GET_ARGUMENT_KIND, "uuid");
    
    if (!uuid_orig) {
        return _mcaWebSendDataWithContentType(connection, "-1", strlen("-1"), "text/plain", 0);
    }
    
    char *uuid_new = _mcaSmallIdToString(_mcaSmallIdFromString(uuid_orig));
    
    char *buffer = (char *)malloc(512);
    snprintf(buffer, 511, "output_link/%s.json", uuid_new);
    char *a = _fFsFileRead(buffer);
    free(uuid_new);
    free(buffer);
    if (!a) {
        return _mcaWebSendDataWithContentType(connection, "-1", strlen("-1"), "text/plain", 0);
    }

    return _mcaWebSendDataWithContentType(connection, a, strlen(a), "application/json", 1);
}
