#include <string.h>

char *_fCopyStringWithLen(const char *c, unsigned int len) {
    return strndup(c, len);
}
char *_fCopyString(const char *c) {
    if (!c) return NULL;

    return _fCopyStringWithLen(c, strlen(c));
}
