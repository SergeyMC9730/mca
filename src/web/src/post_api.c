
//          Sergei Baigerov 2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE.txt or copy at
//          https://www.boost.org/LICENSE_1_0.txt)

#include "fightable/string.h"
#include <mcoc/web.h>

int _mcaProcessApiPost(struct MHD_Connection *connection, const char *req, struct mca_post_context *ctx) {
    if (_fStringEquals(req, "gen_embed")) {
        return _mcaProcessApiPostEmbedGen(connection, req, ctx->str);
    } else if (_fStringEquals(req, "global_search")) {
        return _mcaProcessApiPostGlobalSearch(connection, req, ctx->str);
    }
    return MHD_NO;
}