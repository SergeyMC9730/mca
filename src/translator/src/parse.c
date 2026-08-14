
//          Sergei Baigerov 2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE.txt or copy at
//          https://www.boost.org/LICENSE_1_0.txt)

#include <mcoc/mcoc.h>
#include <string.h>
#include <stdio.h>

void _mcoChatlogProcessDst(struct mco_chatlog_entry *in) {
    if (!in || !in->enable_dst) return;

    struct tm *tm = gmtime(&in->timestamp);
    int month = tm->tm_mon + 1;

    if (month >= 3 && month <= 10) {
        in->timestamp -= 60 * 60; // remove 1 hour to compesate dst
    }
}

unsigned char _mcoParseChatlogEntryWeechat(const char *in_line, struct mco_chatlog_entry *in_result) {
    if (!in_line || !in_result || strlen(in_line) < 19) return 0;

    in_result->timestamp = _mcoUnixFromIrcTimestamp(in_line, in_result->timezone_offset, ARCHIVER_WEECHAT, NULL);
    _mcoChatlogProcessDst(in_result);
    const char *content_start = _mcoFilterChatlogEntry(in_line, ARCHIVER_WEECHAT);

    if (!content_start) {
        in_result->type = MESSAGE_TYPE_UNKNOWN;
        return 0; // failure
    }

    if (content_start[0] == '<') {
        in_result->type = MESSAGE_TYPE_STANDARD;

        const char *sender_start = _mcoAlignUsername(content_start + 1);
        const char *sender_end = strchr(sender_start, '>');
        if (!sender_end || sender_end - sender_start >= MCO_MAX_NAME_LENGTH) {
            return 0; // failure
        }

        const char *actual_sender = sender_start;
        while (actual_sender[0] == '*') actual_sender++;

        int sender_len = sender_end - actual_sender;
        if (sender_len >= MCO_MAX_NAME_LENGTH) {
            sender_len = MCO_MAX_NAME_LENGTH - 1;
        }

        strncpy(in_result->sender, actual_sender, sender_len);
        in_result->sender[sender_len] = 0;

        const char *message_start = sender_end + 1;
        while (message_start[0] == ' ' || message_start[0] == '\t') {
            message_start++;
        }

        int msg_len = strlen(message_start);
        if (msg_len >= MCO_MAX_MESSAGE_LENGTH) {
            msg_len = MCO_MAX_MESSAGE_LENGTH - 1;
        }

        strncpy(in_result->content, message_start, msg_len);
        in_result->content[msg_len] = 0;
    } else {
        in_result->type = MESSAGE_TYPE_SERVER_EVENT;

        const char *actor_start = _mcoAlignUsername(content_start);
        const char *actor_end = actor_start;

        while (actor_end[0] && actor_end[0] != ' ') {
            actor_end++;
        }

        int actor_len = actor_end - actor_start;
        if (actor_len >= MCO_MAX_NAME_LENGTH) {
            actor_len = MCO_MAX_NAME_LENGTH - 1;
        }

        strncpy(in_result->sender, actor_start, actor_len);
        in_result->sender[actor_len] = '\0';

        const char *event_start = actor_end;
        while (event_start[0] == ' ') {
            event_start++;
        }

        int event_len = strlen(event_start);
        if (event_len >= MCO_MAX_MESSAGE_LENGTH) {
            event_len = MCO_MAX_MESSAGE_LENGTH - 1;
        }

        strncpy(in_result->content, event_start, event_len);
        in_result->content[event_len] = '\0';
    }

    return 1;
}

unsigned char _mcoParseChatlogEntryIrssi(const char *in_line, struct mco_chatlog_entry *in_result) {
    /**
     *  --- Log opened Wed Jun 05 18:23:31 2013
        18:23 -!- slowriot_ [slowriot@obrussa.voxelstorm.com] has joined #minecraftonline
        18:23 -!- Irssi: #minecraftonline: Total of 41 nicks [23 ops, 0 halfops, 3 voices, 15 normal]
        18:23 <@McObot> Welcome, slowriot_! (confirmed irc host user)
        18:23 -!- Irssi: Join to #minecraftonline was synced in 10 secs
        18:23 <@McObot> (MCS) <TEllins> la6as
        18:23 <@McObot> (MCS) <la6as> oops
     * 
     */

    if (!in_line || !in_result) return 0;

    if (_mcoIrssiIsLogEvent(in_line)) {
        if (strstr(in_line, " opened ")) {
            char *res = _mcoIrssiGetLogDate(in_line, in_result->irssi_date);
            // printf("opened %s\n", res);
            
            in_result->timestamp = _mcoUnixFromIrcTimestamp(res, in_result->timezone_offset, ARCHIVER_IRSSI, in_result->irssi_date);
            _mcoChatlogProcessDst(in_result);
        }
        return 0;
    }

    if (strncmp(in_line, "--- Day changed ", 16) == 0) {
        char *res = _mcoIrssiGetLogDate(in_line, in_result->irssi_date);
        // printf("day changed %s\n", res);

        in_result->timestamp = _mcoUnixFromIrcTimestamp(res, in_result->timezone_offset, ARCHIVER_IRSSI, in_result->irssi_date);
        _mcoChatlogProcessDst(in_result);
        return 0;
    }

    memcpy(in_result->irssi_date + 11, in_line, 5);
    in_result->timestamp = _mcoUnixFromIrcTimestamp(in_result->irssi_date, in_result->timezone_offset, ARCHIVER_IRSSI, in_result->irssi_date);
    _mcoChatlogProcessDst(in_result);

    const char *content_start = _mcoIrssiGetIncompleteTimestamp(in_line);
    // printf("line=%s\n", in_line);
    if (!content_start) {
        in_result->type = MESSAGE_TYPE_UNKNOWN;
        return 0;
    }

    if (strstr(in_line, "<@McObot>") != NULL) {
        content_start = _mcoIrssiFindBridge(in_line);
        if (!content_start) {
            in_result->type = MESSAGE_TYPE_UNKNOWN;
            return 0;
        }
        if (strncmp(content_start, "(MCS) ", 6) == 0) {
            content_start += 6;

            if (content_start[0] == '<') {
                in_result->type = MESSAGE_TYPE_STANDARD;
                
                const char *sender_start = _mcoAlignUsername(content_start + 1);
                const char *sender_end = strchr(sender_start, '>');
                if (!sender_end || sender_end - sender_start >= MCO_MAX_NAME_LENGTH) {
                    return 0;
                }
                
                int sender_len = sender_end - sender_start;
                if (sender_len >= MCO_MAX_NAME_LENGTH) sender_len = MCO_MAX_NAME_LENGTH - 1;
                strncpy(in_result->sender, sender_start, sender_len);
                in_result->sender[sender_len] = '\0';
                
                const char *message_start = sender_end + 1;
                message_start = _mcoIrssiSkipSpaces(message_start);
                
                int msg_len = strlen(message_start);
                if (msg_len >= MCO_MAX_MESSAGE_LENGTH) msg_len = MCO_MAX_MESSAGE_LENGTH - 1;
                strncpy(in_result->content, message_start, msg_len);
                in_result->content[msg_len] = '\0';
            } else {
                in_result->type = MESSAGE_TYPE_SERVER_EVENT;
                
                const char *actor_start = _mcoAlignUsername(content_start);
                const char *actor_end = actor_start;
                
                while (*actor_end && *actor_end != ' ') {
                    actor_end++;
                }
                
                int actor_len = actor_end - actor_start;
                if (actor_len >= MCO_MAX_NAME_LENGTH) actor_len = MCO_MAX_NAME_LENGTH - 1;
                strncpy(in_result->sender, actor_start, actor_len);
                in_result->sender[actor_len] = '\0';
                
                const char *event_start = actor_end;
                event_start = _mcoIrssiSkipSpaces(event_start);
                
                int event_len = strlen(event_start);
                if (event_len >= MCO_MAX_MESSAGE_LENGTH) event_len = MCO_MAX_MESSAGE_LENGTH - 1;
                strncpy(in_result->content, event_start, event_len);
                in_result->content[event_len] = '\0';
            }
        } else {
            in_result->type = MESSAGE_TYPE_UNKNOWN;
            return 0;
        }
        return 1;
    }

    return 0;
}

unsigned char _mcoParseChatlogEntryZnc(const char *in_line, struct mco_chatlog_entry *in_result) {
    /**
     *  --- DAY CHANGED TO: 2017-03-12 ---
        [05:30:22] *** Joins: phroa (~phroa@173.254.236.155)
        [05:30:44] *** Server sets mode: +cgntz 
        [05:31:24] <McObot> (MCS) ItsFazly left the game.
        [05:32:16] <McObot> (MCS) ItsFazly joined the game.
        [05:32:22] <McObot> (MCS) ItsFazly left the game.
        [05:32:44] <McObot> (MCS) The_hi_guy joined the game.
        [05:32:45] <McObot> (MCS) The_hi_guy is joining for the first time!
        [05:34:51] <McObot> (MCS) Benz1004 earned an achievement: Getting Wood
        [05:36:24] <McObot> (MCS) Benz1004 earned an achievement: Benchmarking
        [05:37:01] <McObot> (MCS) tindwcel joined the game.
        [05:37:55] <McObot> (MCS) <Benz1004> zzzzzzzzzzzzzzzzzzzzzzZZZZZZZZZzzzzzzzzzzzzzZZZZZZZZZZzzzzzzzzZZZZZzzzZZzzzZZzzzZZzzZZZzzZZZzzZZZzzZ
     * 
     */

    if (!in_line || !in_result) return 0;

    if (_mcoZncIsDayChange(in_line)) {
        // printf("Is day change %s\n", in_line);
        memcpy(in_result->irssi_date, in_line + 20, 10);
        in_result->irssi_date[10] = ' ';
        in_result->type = MESSAGE_TYPE_UNKNOWN;
        return 0;
    }
    if (_mcoZncIsZncEvent(in_line)) return 0;

    if (strlen(in_line) <= 15) return 0;

    memcpy(in_result->irssi_date + 11, in_line + 1, 8);
    // "2017-03-12 05:34:51"
    in_result->irssi_date[19] = 0;
    in_result->timestamp = _mcoUnixFromIrcTimestamp(in_result->irssi_date, in_result->timezone_offset, ARCHIVER_ZNC, in_result->irssi_date);
    _mcoChatlogProcessDst(in_result);

    // printf("%s %ld\n", in_result->irssi_date, in_result->timestamp);

    if (in_line[11] == '*') {
        in_result->type = MESSAGE_TYPE_UNKNOWN;
        return 0;
    }

    const char *content_start;

    if (strstr(in_line, "<McObot>") != NULL) {
        content_start = _mcoZncFindBridge(in_line);
        if (!content_start) {
            in_result->type = MESSAGE_TYPE_UNKNOWN;
            return 0;
        }
        if (strncmp(content_start, "(MCS) ", 6) == 0) {
            content_start += 6;

            if (content_start[0] == '<') {
                in_result->type = MESSAGE_TYPE_STANDARD;
                
                const char *sender_start = _mcoAlignUsername(content_start + 1);
                const char *sender_end = strchr(sender_start, '>');
                if (!sender_end || sender_end - sender_start >= MCO_MAX_NAME_LENGTH) {
                    return 0;
                }
                
                int sender_len = sender_end - sender_start;
                if (sender_len >= MCO_MAX_NAME_LENGTH) sender_len = MCO_MAX_NAME_LENGTH - 1;
                strncpy(in_result->sender, sender_start, sender_len);
                in_result->sender[sender_len] = '\0';
                
                const char *message_start = sender_end + 1;
                message_start = _mcoZncSkipSpaces(message_start);
                
                int msg_len = strlen(message_start);
                if (msg_len >= MCO_MAX_MESSAGE_LENGTH) msg_len = MCO_MAX_MESSAGE_LENGTH - 1;
                strncpy(in_result->content, message_start, msg_len);
                in_result->content[msg_len] = '\0';
            } else {
                in_result->type = MESSAGE_TYPE_SERVER_EVENT;
                
                const char *actor_start = _mcoAlignUsername(content_start);
                const char *actor_end = actor_start;
                
                while (*actor_end && *actor_end != ' ') {
                    actor_end++;
                }
                
                int actor_len = actor_end - actor_start;
                if (actor_len >= MCO_MAX_NAME_LENGTH) actor_len = MCO_MAX_NAME_LENGTH - 1;
                strncpy(in_result->sender, actor_start, actor_len);
                in_result->sender[actor_len] = '\0';
                
                const char *event_start = actor_end;
                event_start = _mcoZncSkipSpaces(event_start);
                
                int event_len = strlen(event_start);
                if (event_len >= MCO_MAX_MESSAGE_LENGTH) event_len = MCO_MAX_MESSAGE_LENGTH - 1;
                strncpy(in_result->content, event_start, event_len);
                in_result->content[event_len] = '\0';
            }
        } else {
            in_result->type = MESSAGE_TYPE_UNKNOWN;
            return 0;
        }
        return 1;
    }

    return 0;
}

unsigned char _mcoParseChatlogEntryZncb(const char *in_line, struct mco_chatlog_entry *in_result) {
    /**
     *  --- DAY CHANGED Mon, 01 May 2022 13:26:41 GMT ---
        [11:26:41] NarwhalBot has joined #minecraftonline
        [11:26:41] <McObot> (MCS) <cinnamonci> eh
        [11:26:43] <McObot> (MCS) <****Azeur> jib didnt see upstairs i think
     * 
     */

    if (!in_line || !in_result) return 0;

    if (_mcoZncbIsDayChange(in_line)) {
        // printf("Is day change %s\n", in_line);
        memcpy(in_result->irssi_date, in_line + 20, 12);
        in_result->irssi_date[12] = ' ';
        in_result->type = MESSAGE_TYPE_UNKNOWN;
        return 0;
    }
    if (_mcoZncbIsZncEvent(in_line)) return 0;

    if (strlen(in_line) <= 15) return 0;

    memcpy(in_result->irssi_date + 13, in_line + 1, 8);
    // "02 May 2022 22:00:00"
    in_result->irssi_date[21] = 0;
    in_result->timestamp = _mcoUnixFromIrcTimestamp(in_result->irssi_date, in_result->timezone_offset, ARCHIVER_ZNC_B, in_result->irssi_date);
    _mcoChatlogProcessDst(in_result);

    // printf("%s %ld\n", in_result->irssi_date, in_result->timestamp);

    if (in_line[11] == '*') {
        in_result->type = MESSAGE_TYPE_UNKNOWN;
        return 0;
    }

    const char *content_start;

    if (strstr(in_line, "<McObot>") != NULL) {
        content_start = _mcoZncFindBridge(in_line);
        if (!content_start) {
            in_result->type = MESSAGE_TYPE_UNKNOWN;
            return 0;
        }
        if (strncmp(content_start, "(MCS) ", 6) == 0) {
            content_start += 6;

            if (content_start[0] == '<') {
                in_result->type = MESSAGE_TYPE_STANDARD;
                
                const char *sender_start = _mcoAlignUsername(content_start + 1);
                const char *sender_end = strchr(sender_start, '>');
                if (!sender_end || sender_end - sender_start >= MCO_MAX_NAME_LENGTH) {
                    return 0;
                }
                
                int sender_len = sender_end - sender_start;
                if (sender_len >= MCO_MAX_NAME_LENGTH) sender_len = MCO_MAX_NAME_LENGTH - 1;
                strncpy(in_result->sender, sender_start, sender_len);
                in_result->sender[sender_len] = '\0';
                
                const char *message_start = sender_end + 1;
                message_start = _mcoZncSkipSpaces(message_start);
                
                int msg_len = strlen(message_start);
                if (msg_len >= MCO_MAX_MESSAGE_LENGTH) msg_len = MCO_MAX_MESSAGE_LENGTH - 1;
                strncpy(in_result->content, message_start, msg_len);
                in_result->content[msg_len] = '\0';
            } else {
                in_result->type = MESSAGE_TYPE_SERVER_EVENT;
                
                const char *actor_start = _mcoAlignUsername(content_start);
                const char *actor_end = actor_start;
                
                while (*actor_end && *actor_end != ' ') {
                    actor_end++;
                }
                
                int actor_len = actor_end - actor_start;
                if (actor_len >= MCO_MAX_NAME_LENGTH) actor_len = MCO_MAX_NAME_LENGTH - 1;
                strncpy(in_result->sender, actor_start, actor_len);
                in_result->sender[actor_len] = '\0';
                
                const char *event_start = actor_end;
                event_start = _mcoZncSkipSpaces(event_start);
                
                int event_len = strlen(event_start);
                if (event_len >= MCO_MAX_MESSAGE_LENGTH) event_len = MCO_MAX_MESSAGE_LENGTH - 1;
                strncpy(in_result->content, event_start, event_len);
                in_result->content[event_len] = '\0';
            }
        } else {
            in_result->type = MESSAGE_TYPE_UNKNOWN;
            return 0;
        }
        return 1;
    }

    return 0;
}

unsigned char _mcoParseChatlogEntry(const char *in_line, struct mco_chatlog_entry *in_result, enum mco_archiver_type archiver) {
    switch (archiver) {
        case ARCHIVER_WEECHAT: {
            return _mcoParseChatlogEntryWeechat(in_line, in_result);
        }
        case ARCHIVER_IRSSI: {
            return _mcoParseChatlogEntryIrssi(in_line, in_result);
        }
        case ARCHIVER_ZNC: {
            return _mcoParseChatlogEntryZnc(in_line, in_result);
        }
        case ARCHIVER_ZNC_B: {
            return _mcoParseChatlogEntryZncb(in_line, in_result);
        }
    }
}