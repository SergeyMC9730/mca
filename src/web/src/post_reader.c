
//          Sergei Baigerov 2025.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE.txt or copy at
//          https://www.boost.org/LICENSE_1_0.txt)

#include <mcoc/web.h>
#include <stdio.h>

enum MHD_Result _mcaIteratePost(void *coninfo_cls, enum MHD_ValueKind kind, const char *key,
                                const char *filename, const char *content_type,
                                const char *transfer_encoding, const char *data, uint64_t off,
                                size_t size)
{
    struct mca_post_context *con_info = coninfo_cls;

    printf("%d %s %s %s %s %s %ld %ld\n", (int)kind, key, filename, content_type, transfer_encoding, data, off, size);

    return MHD_YES;
}