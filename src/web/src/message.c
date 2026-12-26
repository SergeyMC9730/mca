// Distributed under the Boost Software License, Version 1.0.
#include <mcoc/web.h>
#include <mcoc/live.h>
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

int mca_parse_id(const char *id, int date[3], uint64_t *off) {
    const char *p=id;
    for (unsigned i=0; i<4; ++i) {
        uint64_t v=0, max=i==3 ? INT64_MAX : INT_MAX;
        if (!p || *p<'0' || *p>'9') return 0;
        do {
            unsigned digit=*p++-'0';
            if (v>(max-digit)/10) return 0;
            v=v*10+digit;
        } while (*p>='0' && *p<='9');
        if (i==3) { *off=v; return !*p; }
        if (*p++!=(i==2 ? '_' : '.')) return 0;
        date[i]=(int)v;
    }
    return 0;
}
unsigned char _mcaMessageIdCorrect(const char *id) {
    int date[3]; uint64_t off;
    return mca_parse_id(id,date,&off);
}
char *_mcaGetMessage(const char *id) {
    int date[3]; uint64_t off;
    if (!mca_parse_id(id,date,&off)) return NULL;
    char path[128];
    snprintf(path,sizeof(path),"output/%02d/%02d/%02d/listing.txt",date[0],date[1],date[2]);
    _mcaArchiveReadLock();
    FILE *fp=fopen(path,"rb");
    if (!fp) { _mcaArchiveReadUnlock(); return NULL; }
    char *line=NULL; size_t cap=0; ssize_t n=-1;
    if (!off || (!fseeko(fp,(off_t)(off-1),SEEK_SET) && fgetc(fp)=='\n')) n=getline(&line,&cap,fp);
    fclose(fp);
    _mcaArchiveReadUnlock();
    if (n<2 || (line[0]!='S' && line[0]!='E') || line[1]!=' ') { free(line); return NULL; }
    if (line[n-1]=='\n') line[n-1]='\0';
    return line;
}
