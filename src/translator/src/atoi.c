
//          Sergei Baigerov 2025.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE.txt or copy at
//          https://www.boost.org/LICENSE_1_0.txt)

#include <ctype.h>

int _mcoAtoi(const char *str, int len) {
    int result = 0;
    for (int i = 0; i < len && isdigit(str[i]); i++) {
        result = result * 10 + (str[i] - '0');
    }
    return result;
}
