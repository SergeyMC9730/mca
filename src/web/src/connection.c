
//          Sergei Baigerov 2025.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE.txt or copy at
//          https://www.boost.org/LICENSE_1_0.txt)

#include <mcoc/web.h>
#include <fightable/string.h>

enum MHD_Result _mcoMhdAnswer(void *cls, struct MHD_Connection *connection,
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
