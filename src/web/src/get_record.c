
//          Sergei Baigerov 2025.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE.txt or copy at
//          https://www.boost.org/LICENSE_1_0.txt)

#include <mcoc/web.h>
#include <mcoc/live.h>
#include <fightable/filesystem.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

int _mcaProcessApiGetRecord(struct MHD_Connection *connection, const char *req) {
    char *dir_buffer = (char *)malloc(1024);
    snprintf(dir_buffer, 1024, "output%s", req + 10);

    char *buffer = (char *)malloc(1024);
    memset(buffer, 0, 1024);

    char *tmp_buffer = (char *)malloc(1024);

    _mcaArchiveReadLock();
    strlcat(buffer, "[", 1024);

    unsigned int p1l = 0;
    char **p1 = _fFsDirectoryList(dir_buffer, &p1l, 0);
    for (unsigned int p1i = 0; p1i < p1l; p1i++) {
        snprintf(tmp_buffer, 1024, "%s/%s", dir_buffer, p1[p1i]);
        int res = _fFsExists(tmp_buffer, 0, 0);
        if (res == 1) {
            char *tmp = strdup(buffer);
            int v = atoi(p1[p1i]);
            snprintf(buffer, 1024, "%s\"%02d\"", tmp, v);
            if (p1i + 1 < p1l) {
                strlcat(buffer, ",", 1024);
            }
            free(tmp);
        }
    }

    if (buffer[strlen(buffer) - 1] == ',') {
        buffer[strlen(buffer) - 1] = 0;
    }

    strlcat(buffer, "]", 1024);

    _mcaArchiveReadUnlock();
    int ret = _mcaWebSendDataWithContentType(connection, buffer, strlen(buffer), "application/json", 1);
    free(dir_buffer);
    free(tmp_buffer);
    return ret;
}
