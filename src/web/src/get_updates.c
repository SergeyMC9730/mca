// Distributed under the Boost Software License, Version 1.0 (see LICENSE.txt).
#include <mcoc/web.h>
#include <mcoc/live.h>
#include <cJSON.h>
#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>

static int parse_u64_param(const char *s, uint64_t *out) {
    if (!s || !*s) return -1;
    uint64_t v = 0;
    for (; *s; ++s) {
        if (*s < '0' || *s > '9') return -1;
        unsigned d = (unsigned)(*s - '0');
        if (v > (UINT64_MAX - d) / 10) return -1;
        v = v * 10 + d;
    }
    *out = v;
    return 0;
}

static int parse_int_param(const char *s, int *out) {
    if (!s || !*s) return -1;
    char *end = NULL;
    errno = 0;
    long v = strtol(s, &end, 10);
    if (errno || end == s || *end || v < INT_MIN || v > INT_MAX) return -1;
    *out = (int)v;
    return 0;
}

static int bad_request(struct MHD_Connection *connection, const char *text) {
    struct MHD_Response *r = MHD_create_response_from_buffer(strlen(text), (void *)text, MHD_RESPMEM_PERSISTENT);
    if (!r) return MHD_NO;
    int ret = MHD_queue_response(connection, MHD_HTTP_BAD_REQUEST, r);
    MHD_destroy_response(r);
    return ret;
}

int _mcaProcessApiGetLiveInfo(struct MHD_Connection *connection, const char *req) {
    (void)req;
    uint64_t cursor = 0;
    int enabled = _mcaLiveInfo(&cursor);
    cJSON *js = cJSON_CreateObject();
    if (!js) return MHD_NO;
    cJSON_AddBoolToObject(js, "enabled", enabled != 0);
    cJSON_AddNumberToObject(js, "cursor", (double)cursor);
    char *body = cJSON_PrintUnformatted(js);
    cJSON_Delete(js);
    if (!body) return MHD_NO;
    return _mcaWebSendDataWithContentType(connection, body, strlen(body), "application/json", 1);
}

int _mcaProcessApiGetUpdates(struct MHD_Connection *connection, const char *req) {
    (void)req;
    const char *ssince = MHD_lookup_connection_value(connection, MHD_GET_ARGUMENT_KIND, "since");
    const char *sy = MHD_lookup_connection_value(connection, MHD_GET_ARGUMENT_KIND, "y");
    const char *sm = MHD_lookup_connection_value(connection, MHD_GET_ARGUMENT_KIND, "m");
    const char *sd = MHD_lookup_connection_value(connection, MHD_GET_ARGUMENT_KIND, "d");
    const char *name = MHD_lookup_connection_value(connection, MHD_GET_ARGUMENT_KIND, "name");
    uint64_t since = 0, cursor = 0;
    if (ssince && parse_u64_param(ssince, &since)) return bad_request(connection, "invalid since");
    int kind = 0, y = 0, m = 0, d = 0;
    if (name) {
        kind = 2;
    } else if (sy || sm || sd) {
        if (!sy || !sm || !sd || parse_int_param(sy, &y) || parse_int_param(sm, &m) || parse_int_param(sd, &d))
            return bad_request(connection, "invalid date");
        kind = 1;
    }
    struct mca_live_update *updates = NULL;
    size_t count = 0;
    int reset = 0;
    if (_mcaLiveGetUpdates(since, kind, y, m, d, name, &cursor, &reset, &updates, &count) != 0)
        return MHD_NO;
    cJSON *js = cJSON_CreateObject(), *records = cJSON_CreateArray();
    if (!js || !records) { cJSON_Delete(js); cJSON_Delete(records); _mcaLiveFreeUpdates(updates, count); return MHD_NO; }
    uint64_t dummy = 0;
    int enabled = _mcaLiveInfo(&dummy);
    cJSON_AddBoolToObject(js, "enabled", enabled != 0);
    cJSON_AddNumberToObject(js, "cursor", (double)cursor);
    cJSON_AddBoolToObject(js, "reset", reset != 0);
    int ok = 1;
    for (size_t i = 0; i < count && ok; ++i) {
        cJSON *r = cJSON_CreateObject();
        if (!r) { ok = 0; break; }
        cJSON_AddStringToObject(r, "message", updates[i].message);
        cJSON_AddStringToObject(r, "id", updates[i].id);
        cJSON_AddNumberToObject(r, "y", updates[i].year);
        cJSON_AddNumberToObject(r, "m", updates[i].month);
        cJSON_AddNumberToObject(r, "d", updates[i].day);
        if (updates[i].ban_change) cJSON_AddNumberToObject(r, "ban", updates[i].ban_change);
        if (!cJSON_AddItemToArray(records, r)) { cJSON_Delete(r); ok = 0; }
    }
    _mcaLiveFreeUpdates(updates, count);
    if (!ok || !cJSON_AddItemToObject(js, "records", records)) {
        if (ok) cJSON_Delete(records);
        cJSON_Delete(js); return MHD_NO;
    }
    char *body = cJSON_PrintUnformatted(js);
    cJSON_Delete(js);
    if (!body) return MHD_NO;
    return _mcaWebSendDataWithContentType(connection, body, strlen(body), "application/json", 1);
}
