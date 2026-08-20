
//          Sergei Baigerov 2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE.txt or copy at
//          https://www.boost.org/LICENSE_1_0.txt)

#include "fightable/string.h"
#include <ctype.h>
#include <fightable/filesystem.h>
#include <mcoc/web.h>
#include <microhttpd.h>
#include <stdio.h>
#include <string.h>


char *_mcaGetMessage(const char *message_id) {
    rsb_array__pchar *r1 = _fSplitString(message_id, '_');
    rsb_array__pchar *r2 = _fSplitString(r1->objects[0], '.');

    int date[3] = {
        atoi(r2->objects[0]),
        atoi(r2->objects[1]),
        atoi(r2->objects[2]),
    };
    unsigned int msg_ptr = atoi(r1->objects[1]);

    _fCleanupSplittedString(r1);
    _fCleanupSplittedString(r2);

    char *path = (char *)malloc(256);
    snprintf(path, 256, "output/%02d/%02d/%02d/listing.txt", date[0], date[1], date[2]);
    // printf("msg_ptr=%d; path=%s\n", msg_ptr, path);

    FILE *fp = fopen(path, "r");
    if (!fp) {
        printf("ERROR: cannot open %s\n", path);

        free(path);
        return NULL;
    }

    char *msgbuf = (char *)malloc(1024);

    fseek(fp, msg_ptr, SEEK_SET);
    fgets(msgbuf, 1024, fp);
    msgbuf[strlen(msgbuf) - 1] = 0;

    free(path);
    fclose(fp);

    if ((msgbuf[0] == 'S' || msgbuf[0] == 'E') && msgbuf[1] == ' ') {
        // printf("got %s\n", msgbuf);
        return msgbuf;
    }

    free(msgbuf);
    return NULL;
}

unsigned char _mcaMessageIdCorrectB(const char *target) {
    size_t target_sz = strlen(target);

    unsigned char not_valid = 0;

    for (unsigned int j = 0; j < target_sz; j++) {
        if (!isdigit(target[j])) {
            return 0;
        }
    }

    return 1;
}

unsigned char _mcaMessageIdCorrect(const char *message_id) {
    if (!message_id) return 0;

    rsb_array__pchar *r1 = _fSplitString(message_id, '_');
    if (!r1 || r1->len != 2) {
        if (r1) _fCleanupSplittedString(r1);
        return 0;
    }

    rsb_array__pchar *r2 = _fSplitString(r1->objects[0], '.');
    if (!r2 || r2->len != 3) {
        _fCleanupSplittedString(r1);
        if (r2) {
            _fCleanupSplittedString(r2);
        }
        return 0;
    }
    
    for (unsigned char i = 0; i < 3; i++) {
        char *target = r2->objects[i];

        if (!_mcaMessageIdCorrectB(target)) {
            _fCleanupSplittedString(r1);
            _fCleanupSplittedString(r2);
            return 0;
        }
    }

    if (!_mcaMessageIdCorrectB(r1->objects[1])) {
        _fCleanupSplittedString(r1);
        _fCleanupSplittedString(r2);
        return 0;
    }

    _fCleanupSplittedString(r1);
    _fCleanupSplittedString(r2);
    return 1;
}