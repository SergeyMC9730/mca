
//          Sergei Baigerov 2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE.txt or copy at
//          https://www.boost.org/LICENSE_1_0.txt)

#pragma once

#include <microhttpd.h>
#include <stdint.h>

#define MCA_WEB_VERSION "1.2.2"
#define MCA_WEB_VERSION_ID 0x010220
#define CON_TYPE_RAW_POST 2

typedef struct cJSON cJSON;

struct mca_post_context {
    int con_type;
    char *str;
    struct MHD_PostProcessor *postprocessor;
    cJSON *req_body;
};

#pragma pack(push, 1)
struct mco_text_pointer {
    unsigned long ptr;
    size_t sz;
};
typedef struct mca_uuid {
    unsigned char e[16];
} mca_uuid;
typedef struct mca_small_id {
    unsigned char e[4];
} mca_small_id;
#pragma pack(pop)

enum mca_sort_alg {
    OldestToNewest = 0,
    NewestToOldest = 1,
    LastDayToPrev = 2
};

int _mcaWebSendDataWithContentType(struct MHD_Connection *connection, char *data, size_t data_size, const char *content_type, unsigned char data_allocated);
int _mcaWebSendFile(struct MHD_Connection *connection, const char *path);

int _mcaProcessApiGetLogs(struct MHD_Connection *connection, const char *req);
int _mcaProcessApiGetRecord(struct MHD_Connection *connection, const char *req);
int _mcaProcessApiGetUserLogs(struct MHD_Connection *connection, const char *req);
int _mcaProcessApiGetWebInfo(struct MHD_Connection *connection, const char *req);
int _mcaProcessApiRenderChat(struct MHD_Connection *connection, const char *req);
int _mcaProcessApiPostEmbedGen(struct MHD_Connection *connection, const char *req, const char *body);
int _mcaProcessApiGetSearchStatus(struct MHD_Connection *connection, const char *req);
int _mcaProcessApiPostGlobalSearch(struct MHD_Connection *connection, const char *req, const char *body);
int _mcaProcessApiGetEmbed(struct MHD_Connection *connection, const char *req);
int _mcaProcessApiGetLogsContext(struct MHD_Connection *connection, const char *req);
int _mcaProcessApiGetLiveInfo(struct MHD_Connection *connection, const char *req);
int _mcaProcessApiGetUpdates(struct MHD_Connection *connection, const char *req);

int _mcaProcessApiReq(struct MHD_Connection *connection, const char *req, const char *method);
int _mcaProcessApiPost(struct MHD_Connection *connection, const char *req, struct mca_post_context *ctx);

int mca_parse_id(const char *id, int date[3], uint64_t *off);
char *_mcaGetMessage(const char *message_id);
unsigned char _mcaMessageIdCorrect(const char *message_id);

mca_uuid _mcaUuidGen();
char *_mcaUuidToString(mca_uuid uuid);
mca_uuid _mcaUuidFromString(const char *str);

mca_small_id _mcaSmallIdGen();
char *_mcaSmallIdToString(mca_small_id uuid);
mca_small_id _mcaSmallIdFromString(const char *str);

enum MHD_Result _mcaMhdAnswer(void *cls, struct MHD_Connection *connection,
                            const char *url,
                            const char *method, const char *version,
                            const char *upload_data,
                            size_t *upload_data_size, void **req_cls);

enum MHD_Result _mcaIteratePost(void *coninfo_cls, enum MHD_ValueKind kind, const char *key,
                                const char *filename, const char *content_type,
                                const char *transfer_encoding, const char *data, uint64_t off,
                                size_t size);

void _mcaRequestCompleted(void *cls, struct MHD_Connection *connection,
                        void **req_cls, enum MHD_RequestTerminationCode toe);

int main(int argc, char **argv);
