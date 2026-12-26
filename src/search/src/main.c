//          Sergei Baigerov 2025.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE.txt or copy at
//          https://www.boost.org/LICENSE_1_0.txt)

#include <mcoc/actor_registry.h>
#include <stdio.h>
#include <string.h>

static int print_result(void *context, const char *year, const char *month,
                        const char *day, uint64_t offset, const char *line) {
    (void)offset;
    if (line) return puts(line) < 0;
    return printf("%s was seen on %s/%s/%s (d/m/yy)\n", (const char *)context,
                  day, month, year) < 0;
}

int main(int argc, char **argv) {
    if (argc < 2) {
        puts("username is not specified");
        return 1;
    } else if (argc < 3) {
        puts("search type not specified (seen;messages)");
        return 1;
    }

    struct mca_actor_query query = { .name = argv[1], .limit = UINT64_MAX, .allow_legacy = 1 };
    if (!strcmp(argv[2], "seen")) query.seen_only = 1;
    else if (strcmp(argv[2], "messages")) {
        puts("unknown mode. use seen;messages");
        return 1;
    }
    if (mca_actor_search("output", &query, print_result, argv[1]) || fflush(stdout) == EOF) {
        fputs("could not read or print actor search results\n", stderr);
        return 1;
    }
    return 0;
}
