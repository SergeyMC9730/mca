
//          Sergei Baigerov 2025.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE.txt or copy at
//          https://www.boost.org/LICENSE_1_0.txt)

#include <mcoc/mcoc.h>
#define _XOPEN_SOURCE
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <time.h>

time_t _mcoUnixFromIrcTimestamp(const char *datetime, int utc_offset, enum mco_archiver_type archiver, const char *ext) {
    switch (archiver) {
        case ARCHIVER_WEECHAT: {
            struct tm tm = {0};

            tm.tm_year = _mcoAtoi(datetime, 4) - 1900;
            tm.tm_mon = _mcoAtoi(datetime + 5, 2) - 1;
            tm.tm_mday = _mcoAtoi(datetime + 8, 2);
            tm.tm_hour = _mcoAtoi(datetime + 11, 2);
            tm.tm_min = _mcoAtoi(datetime + 14, 2);
            tm.tm_sec = _mcoAtoi(datetime + 17, 2);

            return mktime(&tm) - (utc_offset * 60 * 60);
        }
        case ARCHIVER_IRSSI: {
            struct tm tm = {0};
            char full_datetime[32];
            
            if (strlen(datetime) == 5) {
                snprintf(full_datetime, sizeof(full_datetime), "%s %s:00", ext, datetime);
            } else {
                snprintf(full_datetime, sizeof(full_datetime), "%s %s", ext, datetime);
            }

            memcpy(full_datetime + 11, datetime, 5);
            full_datetime[strlen(full_datetime) - 7] = 0;

            return mktime(&tm) - (utc_offset * 60 * 60);
        }
    }
}
