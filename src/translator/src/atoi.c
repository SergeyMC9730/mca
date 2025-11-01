#include <ctype.h>

int _mcoAtoi(const char *str, int len) {
    int result = 0;
    for (int i = 0; i < len && isdigit(str[i]); i++) {
        result = result * 10 + (str[i] - '0');
    }
    return result;
}
