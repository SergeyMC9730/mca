#include <fightable/day_index.h>
#include <stdio.h>

int main(int argc, char **argv) {
    if (argc < 2) { fprintf(stderr,"usage: %s listing.txt [listing.txt ...]\n",argv[0]); return 2; }
    int status=0;
    for (int i=1;i<argc;i++) {
        if (!mca_build_pages(argv[i])) { fprintf(stderr,"cannot index %s\n",argv[i]); status=1; }
    }
    return status;
}
