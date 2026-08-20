
//          Sergei Baigerov 2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE.txt or copy at
//          https://www.boost.org/LICENSE_1_0.txt)

#include <mcoc/web.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const unsigned char __mca_hextable[0xFF] = {
    ['0'] = 0, ['1'] = 1, ['2'] = 2, ['3'] = 3, ['4'] = 4, ['5'] = 5, ['6'] = 6, ['7'] = 7,
    ['8'] = 8, ['9'] = 9, ['a'] = 10, ['b'] = 11, ['c'] = 12, ['d'] = 13, ['e'] = 14, ['f'] = 15,
    ['A'] = 10, ['B'] = 11, ['C'] = 12, ['D'] = 13, ['E'] = 14, ['F'] = 15,
};

mca_uuid _mcaUuidGen() {
    mca_uuid res = {};
    for (unsigned char i = 0; i < 16; i++) {
        res.e[i] = (char)rand();
    }
    return res;
}
char *_mcaUuidToString(mca_uuid uuid) {
    char *res = (char *)malloc(37);

    snprintf(res, 37,
        "%02x%02x%02x%02x-%02x%02x-%02x%02x-%02x%02x-%02x%02x%02x%02x%02x%02x",
        uuid.e[0], uuid.e[1], uuid.e[2], uuid.e[3],
        uuid.e[4], uuid.e[5],
        uuid.e[6], uuid.e[7],
        uuid.e[8], uuid.e[9],
        uuid.e[10], uuid.e[11], uuid.e[12], uuid.e[13], uuid.e[14], uuid.e[15]
    );

    return res;
}
mca_uuid _mcaUuidFromString(const char *str) {
    mca_uuid res = {};
    if (!str || strlen(str) < 36) return res;

    unsigned char *e = (unsigned char*)res.e;

    for (unsigned char i = 0; i < 4; i++) {
        e[i] = (__mca_hextable[(unsigned char)str[i * 2]] << 4) |
               __mca_hextable[(unsigned char)str[i * 2 + 1]];
    }

    e[4] = (__mca_hextable[(unsigned char)str[9]] << 4) |
           __mca_hextable[(unsigned char)str[10]];
    e[5] = (__mca_hextable[(unsigned char)str[11]] << 4) |
           __mca_hextable[(unsigned char)str[12]];

    e[6] = (__mca_hextable[(unsigned char)str[14]] << 4) |
           __mca_hextable[(unsigned char)str[15]];
    e[7] = (__mca_hextable[(unsigned char)str[16]] << 4) |
           __mca_hextable[(unsigned char)str[17]];

    e[8] = (__mca_hextable[(unsigned char)str[19]] << 4) |
           __mca_hextable[(unsigned char)str[20]];
    e[9] = (__mca_hextable[(unsigned char)str[21]] << 4) |
           __mca_hextable[(unsigned char)str[22]];

    for (unsigned char i = 10; i < 16; i++) {
        e[i] = (__mca_hextable[(unsigned char)str[24 + (i - 10) * 2]] << 4) |
               __mca_hextable[(unsigned char)str[25 + (i - 10) * 2]];
    }

    return res;
}

mca_small_id _mcaSmallIdGen() {
    mca_small_id res = {};
    for (unsigned char i = 0; i < 4; i++) {
        res.e[i] = (char)rand();
    }
    return res;
}
char *_mcaSmallIdToString(mca_small_id uuid) {
    char *res = (char *)malloc(37);

    snprintf(res, 37,
        "%02x%02x%02x%02x",
        uuid.e[0], uuid.e[1], uuid.e[2], uuid.e[3]
    );

    return res;
}
mca_small_id _mcaSmallIdFromString(const char *str) {
    mca_small_id res = {};
    if (!str || strlen(str) < 8) return res;

    unsigned char *e = (unsigned char*)res.e;

    for (unsigned char i = 0; i < 4; i++) {
        e[i] = (__mca_hextable[(unsigned char)str[i * 2]] << 4) |
               __mca_hextable[(unsigned char)str[i * 2 + 1]];
    }
    
    return res;
}