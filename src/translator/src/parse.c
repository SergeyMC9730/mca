#include <mcoc/mcoc.h>
#include <string.h>

unsigned char _mcoParseChatlogEntry(const char *in_line, struct mco_chatlog_entry *in_result) {
    if (!in_line || !in_result || strlen(in_line) < 19) return 0;

    in_result->timestamp = _mcoUnixFromIrcTimestamp(in_line, 8);
    const char *content_start = _mcoFilterChatlogEntry(in_line);

    if (!content_start) {
        in_result->type = MESSAGE_TYPE_UNKNOWN;
        return 0; // failure
    }

    if (content_start[0] == '<') {
        in_result->type = MESSAGE_TYPE_STANDARD;

        const char *sender_start = content_start + 1;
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

        const char *actor_start = content_start;
        const char *actor_end = content_start;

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
