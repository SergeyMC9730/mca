#ifndef MCA_DAY_INDEX_H
#define MCA_DAY_INDEX_H

#include <stdint.h>
#include <stdio.h>

#define MCA_PAGE_ROWS 100
/* Optional listing.txt.pages sidecar. Offsets refer to whole lines, not fgets chunks. */
int mca_build_pages(const char *listing);
/* Position at the start of a 1-based page, or EOF for a missing page. */
int mca_seek_page(FILE *fp, const char *listing, uint64_t page);
/* Return the 1-based page only if target is an actual record start, else zero. */
uint64_t mca_context_page(FILE *fp, const char *listing, uint64_t target);

#endif
