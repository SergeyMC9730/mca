//          Sergei Baigerov 2025.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE.txt or copy at
//          https://www.boost.org/LICENSE_1_0.txt)

#include <mcoc/web.h>
#include <mcoc/live.h>
#include <mcoc/actor_registry.h>
#include <cJSON.h>
#include <inttypes.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct user_page { cJSON *lines, *ids; };

enum { page_size = 100 };

static uint64_t page_skip(const char *arg) {
    if (!arg) return 0;
    char *end;
    intmax_t page = strtoimax(arg, &end, 10);
    if (end == arg || *end || page <= 1) return 0;
    uintmax_t n = (uintmax_t)page - 1;
    return n > UINT64_MAX / page_size ? UINT64_MAX : (uint64_t)n * page_size;
}

static int add_string(cJSON *array, const char *value) {
    cJSON *item = cJSON_CreateString(value);
    if (!item) return -1;
    if (cJSON_AddItemToArray(array, item)) return 0;
    cJSON_Delete(item);
    return -1;
}

static int append_line(void *context, const char *year, const char *month,
                       const char *day, uint64_t offset, const char *line) {
    struct user_page *p = context;
    char id[3 * NAME_MAX + 32];
    int n = snprintf(id, sizeof(id), "%s.%s.%s_%" PRIu64, year, month, day, offset);
    if (n < 0 || (size_t)n >= sizeof(id)) return -1;
    return add_string(p->lines, line) || add_string(p->ids, id);
}

int _mcaProcessApiGetUserLogs(struct MHD_Connection *connection, const char *req) {
    (void)req;
    const char *name = MHD_lookup_connection_value(connection, MHD_GET_ARGUMENT_KIND, "name");
    const char *page = MHD_lookup_connection_value(connection, MHD_GET_ARGUMENT_KIND, "page");
    const char *sort = MHD_lookup_connection_value(connection, MHD_GET_ARGUMENT_KIND, "sort");
    if (!name) return MHD_NO;

    char *user = strdup(name);
    if (!user) return MHD_NO;
    // Preserve the historical web query mapping. Registry matching is caseless.
    for (char *p = user; *p; ++p) if (*p == '.' || *p == '/' || *p == '\\') *p = '_';
    long order = sort ? strtol(sort, NULL, 10) : OldestToNewest;
    struct mca_actor_query query = {
        .name = user, .skip = page_skip(page), .limit = page_size,
        .newest_days = order == NewestToOldest || order == LastDayToPrev,
        .newest_messages = order == NewestToOldest
    };
    struct user_page result = { cJSON_CreateArray(), cJSON_CreateArray() };
    char *json = NULL;
    _mcaArchiveReadLock();
    if (result.lines && result.ids && !mca_actor_search("output", &query, append_line, &result) &&
        cJSON_AddItemToArray(result.lines, result.ids)) {
        result.ids = NULL; // ownership moved to the outer array
        json = cJSON_PrintUnformatted(result.lines);
    }
    _mcaArchiveReadUnlock();
    cJSON_Delete(result.lines);
    cJSON_Delete(result.ids);
    free(user);
    if (!json) return MHD_NO;
    // This process uses cJSON's default malloc/free hooks. The sender takes
    // ownership even if creating/queuing the response fails.
    return _mcaWebSendDataWithContentType(connection, json, strlen(json), "application/json", 1);
}
