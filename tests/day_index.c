/* Unit/regression test and optional warm-cache microbenchmark. Run in a fresh
 * temporary directory; no production data needed. */
#include <fightable/day_index.h>
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <inttypes.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

static double now(void) {
    struct timespec ts;
    assert(clock_gettime(CLOCK_MONOTONIC, &ts)==0);
    return ts.tv_sec+ts.tv_nsec*1e-9;
}
static void benchmark(FILE *fp, const char *path, const char *label) {
    double start=now();
    for (int i=0;i<30;i++) {
        assert(mca_seek_page(fp,path,140));
        char buf[64];
        assert(fgets(buf,sizeof buf,fp) && !strcmp(buf,"S player 13900 sample\n"));
    }
    printf("%s: %.3f ms per page-140 seek and one row (30 repeats)\n",label,(now()-start)*1000/30);
}
int main(void) {
    char path[]="day-test-XXXXXX";
    int fd=mkstemp(path); assert(fd>=0);
    FILE *fp=fdopen(fd,"w+b"); assert(fp);
    uint64_t at[201];
    for (int i=0;i<14000;i++) {
        if (i<201) at[i]=ftello(fp);
        assert(fprintf(fp,"S player %d sample%s",i,i==13999 ? "" : "\n")>0);
    }
    assert(!fflush(fp));
    char idx[128]; snprintf(idx,sizeof(idx),"%s.pages",path);
    for (int indexed=0; indexed<=1; indexed++) {
        if (indexed) assert(mca_build_pages(path));
        for (int i=0;i<201;i++) {
            assert(mca_context_page(fp,path,at[i])==(uint64_t)(1+i/100));
            assert(mca_context_page(fp,path,at[i]+1)==0);
        }
        assert(mca_context_page(fp,path,UINT64_MAX)==0);
        assert(mca_seek_page(fp,path,3) && (uint64_t)ftello(fp)==at[200]);
        assert(mca_seek_page(fp,path,141) && fgetc(fp)==EOF);
        benchmark(fp,path,indexed ? "indexed" : "sequential");
    }
    /* Change page starts while leaving the old index in place. */
    fclose(fp); fp=fopen(path,"w+b"); assert(fp);
    for (int i=0;i<101;i++) fputs("x\n",fp);
    assert(!fflush(fp));
    assert(mca_seek_page(fp,path,2) && ftello(fp)==200);
    assert(mca_context_page(fp,path,200)==2);
    fclose(fp);
    assert(!unlink(idx) && !unlink(path));
    puts("day index checks passed");
    return 0;
}
