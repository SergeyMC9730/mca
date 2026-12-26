// Distributed under the Boost Software License, Version 1.0 (see LICENSE.txt).
#ifndef MCA_PLAYER_INDEX_H
#define MCA_PLAYER_INDEX_H

#include <stdint.h>

/* Callback: zero to continue, positive to finish, negative on error. */
typedef int (*mca_player_day)(void *, const char *const date[3], uint64_t count, unsigned width);
/* 0 completed, 1 no index (use registry scan), -1 unreadable/incompatible. */
int mca_player_days(const char *root, const char *name, int reverse, unsigned requested_width,
                    mca_player_day visit, void *context);

#endif
