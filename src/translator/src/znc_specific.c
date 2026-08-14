
//          Sergei Baigerov 2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE.txt or copy at
//          https://www.boost.org/LICENSE_1_0.txt)

#include <ctype.h>
#include <mcoc/mcoc.h>
#include <string.h>

unsigned char _mcoZncIsDayChange(const char *line) {
    if (!line) return 0;

    return strncmp(line, "--- DAY CHANGED TO: ", 20) == 0;
}
const char *_mcoZncSkipSpaces(const char *line) {
    if (!line) return NULL;

    while (line[0] != 0 && (line[0] == ' ' || line[0] == '\t')) {
        line++;
    }
    return line;
}
const char *_mcoZncGetTime(const char *line, char *buffer) {
    if (!line || !buffer) return NULL;

    if (
        isdigit(line[1]) &&
        isdigit(line[2]) &&
        line[3] == ':' &&
        isdigit(line[4]) &&
        isdigit(line[5]) &&
        line[6] == ':' &&
        isdigit(line[7]) &&
        isdigit(line[8])
    ) {
        memcpy(buffer, line + 1, 8);
        buffer[8] = 0;
        return buffer;
    }
    return NULL;
}

const char *_mcoZncFindBridge(const char *line) {
    if (!line) return NULL;

    const char *mcobot_pos = strstr(line, "<McObot>");
    if (!mcobot_pos) return NULL;
    
    mcobot_pos += 8;
    return _mcoZncSkipSpaces(mcobot_pos);
}

unsigned char _mcoZncIsZncEvent(const char *line) {
    if (!line) return 0;

    return strncmp(line, "--- ", 4) == 0;
}