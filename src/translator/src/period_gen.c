
//          Sergei Baigerov 2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE.txt or copy at
//          https://www.boost.org/LICENSE_1_0.txt)

#include <mcoc/mcoc.h>
#include <string.h>
#include <stdlib.h>
#include <time.h>

struct mca_period _mcoGenPeriod(const char *pstring) {
    struct mca_period res = {};

    if (!pstring) return res;
    if (strlen(pstring) < 8) return res;

    char month[4] = {};
    char year[5] = {};

    memcpy(month, pstring, 3);
    memcpy(year, pstring + 4, 4);

    if (!strcmp(month, "jan")) res.month = 1;
    else if (!strcmp(month, "feb")) res.month = 2; 
    else if (!strcmp(month, "mar")) res.month = 3;
    else if (!strcmp(month, "apr")) res.month = 4;
    else if (!strcmp(month, "may")) res.month = 5;
    else if (!strcmp(month, "jun")) res.month = 6;
    else if (!strcmp(month, "jul")) res.month = 7;
    else if (!strcmp(month, "aug")) res.month = 8;
    else if (!strcmp(month, "sep")) res.month = 9;
    else if (!strcmp(month, "oct")) res.month = 10;
    else if (!strcmp(month, "nov")) res.month = 11;
    else if (!strcmp(month, "dec")) res.month = 12;    
    
    res.year = atoi(year);

    return res;
}

unsigned char _mcoTimestampInPeriods(time_t t, struct mca_period *p, size_t psz) {
    if (!p || psz == 0) return 0;

    unsigned char flag = 0;
    for (size_t i = 0; i < psz; i++) {
        flag |= _mcoTimestampInPeriod(t, p[i]);
    }
    
    return flag;
}
unsigned char _mcoTimestampInPeriod(time_t t, struct mca_period p) {
    struct tm *time_info = gmtime(&t);
    int month = time_info->tm_mon + 1;
    int year = time_info->tm_year + 1900;

    return p.month == month && p.year == year;
}