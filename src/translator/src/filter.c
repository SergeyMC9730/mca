#include <string.h>

const char *_mcoFilterChatlogEntry(const char *in_line) {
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
