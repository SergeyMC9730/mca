
//          Sergei Baigerov 2024 - 2025.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE.txt or copy at
//          https://www.boost.org/LICENSE_1_0.txt)

#pragma once

#include <rsb/rsb_array_pchar.h>

#ifdef __cplusplus
extern "C" {
#endif

char *_fCopyString(const char *c);
char *_fCopyStringWithLen(const char *c, unsigned int len);

rsb_array__pchar *_fSplitString(const char *string, const char delimiter);
void _fCleanupSplittedString(rsb_array__pchar *array);

int _fGetUtf8AtIndex(const char *utf_string, unsigned int char_index);
int _fGetUtf8AtIndexWithLen(const char *utf_string, unsigned int char_index, unsigned int buffer_len);

unsigned int _fGetUtf8ByteOffset(const char *utf_string, unsigned int char_index);
unsigned int _fGetUtf8ByteOffsetWithLen(const char *utf_string, unsigned int char_index, unsigned int buffer_len);

unsigned char _fStringEndsWith(const char *str, const char *substr);
unsigned char _fStringStartsWith(const char *str, const char *substr);
unsigned char _fStringEquals(const char *str1, const char *str2);

char *_fStringUrlToFile(const char *url, const char *prefix_path);

void _fStringReplaceAscii(char *string, char find, char replace);

char *_fStringConcatString(char **string_array, unsigned int index_offset, unsigned int total_indexes);

void _fStringLowercase(char *str);
void _fStringUppercase(char *str);

#ifdef __cplusplus
}
#endif
