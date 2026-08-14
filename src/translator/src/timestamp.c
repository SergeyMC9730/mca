
//          Sergei Baigerov 2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE.txt or copy at
//          https://www.boost.org/LICENSE_1_0.txt)

#define _XOPEN_SOURCE
#define _GNU_SOURCE
#include <mcoc/mcoc.h>
#include <stdio.h>
#include <time.h>
#include <string.h>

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
            tm.tm_isdst = 0;

            return timegm(&tm) - (utc_offset * 60 * 60);
        }
        case ARCHIVER_IRSSI: {
            struct tm tm = {0};

            if (strptime(datetime, "%a %b %d %H:%M:%S %Y", &tm) == NULL) {
                return -1;  // Parsing failed
            }
            tm.tm_isdst = 0;

            return timegm(&tm) - (utc_offset * 60 * 60);
        }
        case ARCHIVER_ZNC: {
            struct tm tm = {0};

            if (strptime(datetime, "%Y-%m-%d %H:%M:%S", &tm) == NULL) {
                return -1;
            }
            tm.tm_isdst = 0;

            return timegm(&tm) - (utc_offset * 60 * 60);
        }
        case ARCHIVER_ZNC_B: {
            struct tm tm = {0};

            if (strptime(datetime, "%d %b %Y %H:%M:%S", &tm) == NULL) {
                return -1;
            }
            tm.tm_isdst = 0;

            return timegm(&tm) - (utc_offset * 60 * 60);
        }
    }

    return -1;
}