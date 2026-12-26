// Distributed under the Boost Software License, Version 1.0.
#include <mcoc/web.h>
#include <mcoc/live.h>
#include <fightable/day_index.h>
#include <inttypes.h>
#include <stdio.h>
#include <string.h>

int _mcaProcessApiGetLogsContext(struct MHD_Connection *connection, const char *req) {
    const char *mid=MHD_lookup_connection_value(connection,MHD_GET_ARGUMENT_KIND,"mid");
    int date[3]; uint64_t off,page=0;
    _mcaArchiveReadLock();
    if (mca_parse_id(mid,date,&off)) {
        char path[128];
        snprintf(path,sizeof(path),"output/%02d/%02d/%02d/listing.txt",date[0],date[1],date[2]);
        FILE *fp=fopen(path,"rb");
        if (fp) { page=mca_context_page(fp,path,off); fclose(fp); }
    }
    _mcaArchiveReadUnlock();
    if (!page) return _mcaWebSendDataWithContentType(connection,"-1",2,"text/plain",0);
    char buf[32];
    snprintf(buf,sizeof(buf),"%" PRIu64,page);
    char *body=strdup(buf);
    return body ? _mcaWebSendDataWithContentType(connection,body,strlen(buf),"text/plain",1) : MHD_NO;
}
