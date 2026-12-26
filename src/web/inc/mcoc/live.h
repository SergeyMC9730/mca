// Distributed under the Boost Software License, Version 1.0 (see LICENSE.txt).
#pragma once

#include <stdint.h>
#include <stddef.h>

struct mca_live_config {
    const char *logfile;
    const char *format;
    int timezone_offset;
    unsigned char enable_dst;
    unsigned poll_ms;
};

struct mca_live_update {
    uint64_t seq, offset;
    int year, month, day;
    int ban_change; /* 1 = banned, -1 = unbanned, 0 = unchanged */
    char *message;
    char id[80];
};

/* Tail and append thread. Reads only complete lines appended after startup. */
int _mcaLiveStart(const struct mca_live_config *config);
void _mcaLiveStop(void);

/* Poll cursor and records. Caller owns result->updates and each message. */
int _mcaLiveInfo(uint64_t *cursor);
int _mcaLiveGetUpdates(uint64_t since, int filter_kind, int y, int m, int d,
                       const char *name, uint64_t *cursor, int *reset,
                       struct mca_live_update **updates, size_t *count);
void _mcaLiveFreeUpdates(struct mca_live_update *updates, size_t count);

/* Serialize archive readers against append batches in this process. */
void _mcaArchiveReadLock(void);
void _mcaArchiveReadUnlock(void);
