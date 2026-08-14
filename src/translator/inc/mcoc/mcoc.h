
//          Sergei Baigerov 2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE.txt or copy at
//          https://www.boost.org/LICENSE_1_0.txt)

#pragma once

#include <time.h>

#define MCO_MAX_LINE_LENGTH 1024
#define MCO_MAX_NAME_LENGTH 128
#define MCO_MAX_MESSAGE_LENGTH 1024

enum mco_message_type {
    MESSAGE_TYPE_STANDARD,
    MESSAGE_TYPE_SERVER_EVENT,
    MESSAGE_TYPE_UNKNOWN
};

enum mco_archiver_type {
    ARCHIVER_WEECHAT,
    ARCHIVER_IRSSI,
    ARCHIVER_ZNC,
    ARCHIVER_ZNC_B
};

struct mco_chatlog_entry {
    time_t timestamp;
    enum mco_message_type type;
    char sender[MCO_MAX_NAME_LENGTH];
    char content[MCO_MAX_MESSAGE_LENGTH];

    char irssi_date[MCO_MAX_MESSAGE_LENGTH];

    int timezone_offset; // 8 -6
    unsigned char enable_dst;
};

struct mca_period {
    int month;
    int year;
};

time_t _mcoUnixFromIrcTimestamp(const char *in_datetime, int utc_offset, enum mco_archiver_type archiver, const char *ext);
const char *_mcoFilterChatlogEntry(const char *in_line, enum mco_archiver_type archiver);
unsigned char _mcoParseChatlogEntry(const char *in_line, struct mco_chatlog_entry *in_result, enum mco_archiver_type archiver);
const char *_mcoAlignUsername(const char *username);

int _mcoAtoi(const char *str, int len);

unsigned char _mcoIrssiIsLogEvent(const char *line);
char *_mcoIrssiGetLogDate(const char *event_line, char *buffer);
const char* _mcoIrssiGetIncompleteTimestamp(const char *line);
const char *_mcoIrssiSkipSpaces(const char *line);
const char *_mcoIrssiFindBridge(const char *line);

unsigned char _mcoZncIsDayChange(const char *line);
unsigned char _mcoZncIsZncEvent(const char *line);
const char *_mcoZncSkipSpaces(const char *line);
const char *_mcoZncFindBridge(const char *line);

unsigned char _mcoZncbIsDayChange(const char *line);
const char *_mcoZncbSkipSpaces(const char *line);
const char *_mcoZncbFindBridge(const char *line);
unsigned char _mcoZncbIsZncEvent(const char *line);

struct mca_period _mcoGenPeriod(const char *pstring); 
unsigned char _mcoTimestampInPeriods(time_t t, struct mca_period *p, size_t psz);
unsigned char _mcoTimestampInPeriod(time_t t, struct mca_period p);