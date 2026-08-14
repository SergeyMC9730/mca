
//          Sergei Baigerov 2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE.txt or copy at
//          https://www.boost.org/LICENSE_1_0.txt)

#include <mcoc/mcoc.h>
#include <string.h>

unsigned char _mcoZncbIsDayChange(const char *line) {
    if (!line) return 0;

    return strncmp(line, "--- DAY CHANGED ", 16) == 0;
}
const char *_mcoZncbSkipSpaces(const char *line) {
    if (!line) return NULL;

    while (line[0] != 0 && (line[0] == ' ' || line[0] == '\t')) {
        line++;
    }
    return line;
}

const char *_mcoZncbFindBridge(const char *line) {
    if (!line) return NULL;

    const char *mcobot_pos = strstr(line, "<McObot>");
    if (!mcobot_pos) return NULL;
    
    mcobot_pos += 8;
    return _mcoZncbSkipSpaces(mcobot_pos);
}

unsigned char _mcoZncbIsZncEvent(const char *line) {
    if (!line) return 0;

    return strncmp(line, "--- ", 4) == 0;
}