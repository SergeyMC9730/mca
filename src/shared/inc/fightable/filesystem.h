
//          Sergei Baigerov 2024 - 2025.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE.txt or copy at
//          https://www.boost.org/LICENSE_1_0.txt)

#if defined(TARGET_WIN32)
#define FS_PATH_SEPARATOR '\\'
#elif defined(TARGET_UNIX)
#define FS_PATH_SEPARATOR '/'
#endif

#ifdef __cplusplus
extern "C" {
#endif

// copies directory recursively. returns 1 on success
unsigned char _fFsDirectoryCopy(const char *path, const char *destination_path);

// creates directory. returns 1 on success
unsigned char _fFsDirectoryCreate(const char *path);

// get directory listing (not recursive). returns non-NULL pointer on success
char **_fFsDirectoryList(const char *path, unsigned int *object_amount, unsigned char with_prev_path);

// path and destination_path should also contain filename. returns 1 on success
unsigned char _fFsFileCopy(const char *path, const char *destination_path);

// tries to access fs entry. possible return values:
// 0 - failure (invalid arguments or nonexistent path) and insensitive is 0
// 1 - path (file entry) exists and is_file is 1 and insensitive is 0
// 1 - path (directory entry) exists and is_file is 0 and insensitive is 0
// 2 - path exists (file entry) and is_file is 0 and insensitive is 0
// 2 - path exists (directory entry) and is_file is 1 and insensitive is 0
// -1 - path doesn't exist and insensitive is 1
// -2 - failure (invalid arguments or nonexistent path) and insensitive is 1
// >= 0 - path exists and is index number for _fFsDirectoryList
int _fFsExists(const char *path, unsigned char is_file, unsigned char insensitive);

// read file in binary mode (rb)
char *_fFsFileRead(const char *path);

#ifdef __cplusplus
}
#endif
