
//          Sergei Baigerov 2024 - 2025.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE.txt or copy at
//          https://www.boost.org/LICENSE_1_0.txt)

#include <fightable/string.h>
#include <fightable/filesystem.h>

#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <string.h>

// path and destination_path should also contain filename. returns 1 on success
unsigned char _fFsFileCopy(const char *path, const char *destination_path) {
    if (!path || !destination_path) return 0;

    FILE *src_file = fopen(path, "rb");
    if (!src_file) return 0;

    FILE *dest_file = fopen(destination_path, "wb");
    if (!dest_file) {
        fclose(src_file);
        return 0;
    }

    void *buffer = malloc(512);
    size_t bytes = 0;
    int success = 1;

    while ((bytes = fread(buffer, 1, sizeof(buffer), src_file)) > 0) {
        if (fwrite(buffer, 1, bytes, dest_file) != bytes) {
            success = 0;
            break;
        }
    }

    fclose(src_file);
    fclose(dest_file);

    free(buffer);

    return success;
}

// tries to access fs entry. possible return values:
// 0 - failure (invalid arguments or nonexistent path)
// 1 - path (file entry) exists and is_file is 1
// 1 - path (directory entry) exists and is_file is 0
// 2 - path exists (file entry) and is_file is 0
// 2 - path exists (directory entry) and is_file is 1
int _fFsExists(const char *path, unsigned char is_file, unsigned char insensitive) {
    if (!path) {
        return (!insensitive) ? 0: -2;
    }

    if (insensitive) {
        // printf("INSENSITIVE\n");

        char *path2 = _fCopyString(path);
        char *path3 = _fCopyString(path);
        unsigned int l = strlen(path2);

        _fStringLowercase(path3);

        // printf("copied string: %s\n", path2);

        path2[l - 1] = 0;
        for (int i = l - 1; i >= 0; i--) {
            if (path2[i] == '/' || path2[i] == '\\') {
                path2[i] = '\0';
                break;
            }
        }

        //printf("DIR=%s", path2);

        unsigned int n = 0;
        char **list = _fFsDirectoryList(path2, &n, 1);

        // printf("n=%d\n", n);

        int found = -1;

        for (unsigned int i = 0; i < n; i++) {
            char *str_a = list[i];
            _fStringLowercase(str_a);
            // printf("%u/%u -> %s (want %s)\n", i, n, str_a, path);

            if (_fStringEquals(path3, str_a)) {
                found = i;
                break;
            }
        }

        for (unsigned int i = 0; i < n; i++) {
            char *str_a = list[i];
            free(str_a);
        }
        free(list);
        free(path2);
        free(path3);

        return found;
    }

    struct stat st;
    int sres = stat(path, &st);
    if (sres == -1) {
        return 0;
    }

    if ((!S_ISDIR(st.st_mode) && is_file) || (S_ISDIR(st.st_mode) && !is_file)) {
        return 1;
    }
    return 2;
}

// read file in binary mode (rb)
char *_fFsFileRead(const char *path) {
    if (!path) return NULL;

    FILE *fp = fopen(path, "rb");
    if (!fp) return NULL;

    fseek(fp, 0L, SEEK_END);

    long sz = ftell(fp);
    char *data = (char*)malloc(sz + 1);
    data[sz] = 0;
    
    fseek(fp, 0L, SEEK_SET);
    fread(data, sizeof(char), sz, fp);

    fclose(fp);

    return data;
}