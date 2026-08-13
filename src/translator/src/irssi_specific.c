
//          Sergei Baigerov 2025.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE.txt or copy at
//          https://www.boost.org/LICENSE_1_0.txt)

#include <mcoc/mcoc.h>
#include <string.h>
#include <stdlib.h>
#include <ctype.h>

unsigned char _mcoIrssiIsLogEvent(const char *line) {
    return strncmp(line, "--- Log ", 8) == 0;
}

char *_mcoIrssiGetLogDate(const char *event_line, char *date_buffer) {
    const char *date_start = NULL;
    unsigned char day_changed = 0;
    
    if (strstr(event_line, " opened ")) {
        // --- Log opened Wed Jun 05 18:23:31 2013
        date_start = strstr(event_line, " opened ");
        if (date_start) date_start += 8;
    } else if (strstr(event_line, "--- Day changed ")) {
        // --- Day changed Sun Jun 09 2013
        day_changed = 1;
        date_start = event_line + 16;
    }
    
    if (!date_start) return 0;

    if (!day_changed) {
        int copied = 0;
        const char *ptr = date_start;
        while (*ptr && copied < MCO_MAX_LINE_LENGTH - 1) {
            date_buffer[copied++] = *ptr++;
            if (copied > 20 && isdigit(date_buffer[copied-4]) && isdigit(date_buffer[copied-3]) && 
                isdigit(date_buffer[copied-2]) && isdigit(date_buffer[copied-1])) {
                break;
            }
        }
        date_buffer[copied + 9] = '\0';
        return copied > 0 ? date_buffer : NULL;
    } else {
        memcpy(date_buffer, date_start, 10);
        memcpy(date_buffer + 21, date_start + 12, 4);
        return date_buffer;
    }
}
const char* _mcoIrssiGetIncompleteTimestamp(const char *line) {
    if (
        isdigit(line[0]) &&
        isdigit(line[1]) &&
        line[2] == ':' &&
        isdigit(line[3])
        && isdigit(line[4])
    ) {
        return line + 6;
    }
    return NULL;
}
const char *_mcoIrssiSkipSpaces(const char *line) {
    while (line[0] != 0 && (line[0] == ' ' || line[0] == '\t')) {
        line++;
    }
    return line;
}

const char *_mcoIrssiFindBridge(const char *line) {
    const char *mcobot_pos = strstr(line, "<@McObot>");
    if (!mcobot_pos) return NULL;
    
    mcobot_pos += 9;
    return _mcoIrssiSkipSpaces(mcobot_pos);
}