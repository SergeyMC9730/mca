#pragma once

#include <time.h>

#define MCO_MAX_LINE_LENGTH 512
#define MCO_MAX_NAME_LENGTH 64
#define MCO_MAX_MESSAGE_LENGTH 512

enum mco_message_type {
    MESSAGE_TYPE_STANDARD,
    MESSAGE_TYPE_SERVER_EVENT,
    MESSAGE_TYPE_UNKNOWN
};

struct mco_chatlog_entry {
    time_t timestamp;
    enum mco_message_type type;
    char sender[MCO_MAX_NAME_LENGTH];
    char content[MCO_MAX_MESSAGE_LENGTH];
};

time_t _mcoUnixFromIrcTimestamp(const char *in_datetime, int utc_offset);
const char *_mcoFilterChatlogEntry(const char *in_line);
unsigned char _mcoParseChatlogEntry(const char *in_line, struct mco_chatlog_entry *in_result);

int _mcoAtoi(const char *str, int len);
