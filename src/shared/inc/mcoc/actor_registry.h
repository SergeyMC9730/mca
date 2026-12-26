// Distributed under the Boost Software License, Version 1.0 (see LICENSE.txt).
#pragma once

#include <stdint.h>

struct mca_actor_query {
    const char *name;
    uint64_t skip, limit;
    int newest_days, newest_messages;
    int seen_only, allow_legacy;
};

// All strings are borrowed for this call only. In seen_only mode line is NULL,
// and the callback runs once per matching day without opening listing.txt.
// Return zero on success; a nonzero return aborts traversal.
typedef int (*mca_actor_visit)(void *context, const char *year, const char *month,
                              const char *day, uint64_t offset, const char *line);

// Scan output/YY/MM/DD under root (pass "output" as root). Returns 0 for
// success, including no matches, or -1 on failure. Registries use native byte
// order, uint32 counts and native-word offset/length pairs. Set the environment
// variable MCA_REGISTRY_WORD_BYTES to 4 or 8 when reading a different word
// size. Legacy actors/<name>.bin always uses the native packed long/int ABI.
int mca_actor_search(const char *root, const struct mca_actor_query *query,
                     mca_actor_visit visit, void *context);
