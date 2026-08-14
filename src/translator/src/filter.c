
//          Sergei Baigerov 2025.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE.txt or copy at
//          https://www.boost.org/LICENSE_1_0.txt)

#include <string.h>
#include <mcoc/mcoc.h>

const char *_mcoFilterChatlogEntry(const char *in_line, enum mco_archiver_type archiver) {
    const char *ptr = in_line;

    while (ptr[0] != 0 && ptr[0] != '\t') {
        ptr++;
        if (ptr - in_line > 25) return NULL;
    }
    if (ptr[0] != '\t') return NULL;

    ptr++;
    if (strncmp(ptr, "@McObot", 7)) {
        return NULL;
    }
    ptr += 7;

    if (ptr[0] != '\t') return NULL;
    ptr++;

    if (strncmp(ptr, "(MCS)", 5)) {
        return NULL;
    }
    ptr += 5;

    while (ptr[0] == ' ' || ptr[0] == '\t') {
        ptr++;
    }

    if (ptr[0]) return ptr;
    return NULL;
}

const char *_mcoAlignUsername(const char *username) {
    if (!username) return NULL;

    unsigned int offset = 0;
    for (
        unsigned int i = 0;
        i < strlen(username) && 
            (username[i] == '*' || username[i] == ' ' || username[i] == '<');
        i++
    ) offset = i + 1;
    return username + offset;
}