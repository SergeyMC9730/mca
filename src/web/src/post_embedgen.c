
//          Sergei Baigerov 2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE.txt or copy at
//          https://www.boost.org/LICENSE_1_0.txt)

#include <mcoc/web.h>
#include <microhttpd.h>
#include <cJSON.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <fightable/filesystem.h>

int _mcaProcessApiPostEmbedGen(struct MHD_Connection *connection, const char *req, const char *body) {
    if (!body) {
        const char *err = "-1";
        return _mcaWebSendDataWithContentType(connection, (char*)err, strlen(err), "text/plain", 0);
    }

    cJSON *json = cJSON_Parse(body);
    if (!json || !cJSON_IsArray(json)) {
        if (json) {
            cJSON_Delete(json);
        }
        const char *err = "-2";
        return _mcaWebSendDataWithContentType(connection, (char*)err, strlen(err), "text/plain", 0);
    }

    if (cJSON_GetArraySize(json) == 0) {
        const char *err = "-2";
        cJSON_Delete(json);
        return _mcaWebSendDataWithContentType(connection, (char*)err, strlen(err), "text/plain", 0);
    }

    if (cJSON_GetArraySize(json) > 500) {
        const char *err = "-4";
        cJSON_Delete(json);
        return _mcaWebSendDataWithContentType(connection, (char*)err, strlen(err), "text/plain", 0);
    }

    cJSON *e = NULL;
    for (unsigned int i = 0; i < cJSON_GetArraySize(json); i++) {
        e = cJSON_GetArrayItem(json, i);
        if (e == NULL) continue;
        if (!cJSON_IsString(e)) {
            const char *err = "-3";
            cJSON_Delete(json);
            return _mcaWebSendDataWithContentType(connection, (char*)err, strlen(err), "text/plain", 0);
        }
    }

    mca_small_id u = _mcaSmallIdGen();
    char *us = _mcaSmallIdToString(u);
    char *buffer = (char *)malloc(512);

    _fFsDirectoryCreate("output_link");
    snprintf(buffer, 511, "output_link/%s.json", us);
    // free(us);

    cJSON *link_obj = cJSON_CreateArray();
    cJSON *link_obj2 = cJSON_CreateArray();

    e = NULL;
    
    for (unsigned int i = 0; i < cJSON_GetArraySize(json); i++) {
        e = cJSON_GetArrayItem(json, i);
        if (e == NULL) {
            continue;
        }
        char *es = cJSON_GetStringValue(e);
        if (!_mcaMessageIdCorrect(es)) {
            printf("invalid mid %s\n", es);
            continue;
        }
        char *es_msg = _mcaGetMessage(es);
        if (es_msg == NULL) {
            printf("cannot find mid %s\n", es);
            continue;
        }
        cJSON_AddItemToArray(link_obj, cJSON_CreateString(es_msg));
        cJSON_AddItemToArray(link_obj2, cJSON_CreateString(es));
        free(es_msg);
    }
    if (cJSON_GetArraySize(link_obj) == 0) {
        const char *err = "-5";
        free(buffer);
        cJSON_Delete(json);
        cJSON_Delete(link_obj);
        free(us);
        return _mcaWebSendDataWithContentType(connection, (char*)err, strlen(err), "text/plain", 0);
    }
    cJSON_AddItemToArray(link_obj, link_obj2);

    FILE *f = fopen(buffer, "wb");
    if (!f) {
        free(buffer);
        cJSON_Delete(json);
        cJSON_Delete(link_obj);
        free(us);
        const char *err = "-6";
        return _mcaWebSendDataWithContentType(connection, (char*)err, strlen(err), "text/plain", 0);
    }
    char *output = cJSON_PrintUnformatted(link_obj);
    unsigned long r = fwrite(output, strlen(output), 1, f);
    fclose(f);
    free(buffer);
    cJSON_Delete(json);
    cJSON_Delete(link_obj);
    free(output);
    if (r != 1) {
        free(us);
        const char *err = "-5";
        return _mcaWebSendDataWithContentType(connection, (char*)err, strlen(err), "text/plain", 0);
    }

    int ret = _mcaWebSendDataWithContentType(connection, us, strlen(us), "text/plain", 1);
    return ret;
}