#include <mcoc/mcoc.h>
#include <stdlib.h>

time_t _mcoUnixFromIrcTimestamp(const char *datetime, int utc_offset) {
    struct tm tm = {0};

    tm.tm_year = _mcoAtoi(datetime, 4) - 1900;
    tm.tm_mon = _mcoAtoi(datetime + 5, 2) - 1;
    tm.tm_mday = _mcoAtoi(datetime + 8, 2);
    tm.tm_hour = _mcoAtoi(datetime + 11, 2);
    tm.tm_min = _mcoAtoi(datetime + 14, 2);
    tm.tm_sec = _mcoAtoi(datetime + 17, 2);

    return mktime(&tm) - (utc_offset * 60 * 60);
}
