// Distributed under the Boost Software License, Version 1.0.
#include <mcoc/web.h>
#include <mcoc/live.h>
#include <fightable/day_index.h>
#include <cJSON.h>
#include <inttypes.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

int _mcaProcessApiGetLogs(struct MHD_Connection *connection, const char *req) {
    const char *sy = MHD_lookup_connection_value(connection, MHD_GET_ARGUMENT_KIND, "y");
    const char *sm = MHD_lookup_connection_value(connection, MHD_GET_ARGUMENT_KIND, "m");
    const char *sd = MHD_lookup_connection_value(connection, MHD_GET_ARGUMENT_KIND, "d");
    const char *sp = MHD_lookup_connection_value(connection, MHD_GET_ARGUMENT_KIND, "page");
    if (!sy || !sm || !sd) return MHD_NO;
    int y=atoi(sy), m=atoi(sm), d=atoi(sd);
    long page=sp ? strtol(sp,NULL,10) : 1;
    char path[128];
    snprintf(path,sizeof(path),"output/%02d/%02d/%02d/listing.txt",y,m,d);
    _mcaArchiveReadLock();
    FILE *fp=fopen(path,"rb");
    if (!fp) { _mcaArchiveReadUnlock(); return MHD_NO; }
    cJSON *js=cJSON_CreateArray(), *ids=cJSON_CreateArray();
    char *line=NULL, *body=NULL;
    size_t cap=0;
    if (js && ids && mca_seek_page(fp,path,page>0 ? page : 1)) {
        off_t off=ftello(fp);
        int ok=off>=0;
        for (unsigned i=0; ok && i<MCA_PAGE_ROWS; ++i) {
            ssize_t n=getline(&line,&cap,fp);
            if (n<0) { ok=feof(fp) && !ferror(fp); break; }
            char id[96];
            snprintf(id,sizeof(id),"%02d.%02d.%02d_%" PRIu64,y,m,d,(uint64_t)off);
            off+=n;
            if (line[n-1]=='\n') line[n-1]='\0';
            cJSON *msg=cJSON_CreateString(line), *key=cJSON_CreateString(id);
            if (!msg || !key) { cJSON_Delete(msg); cJSON_Delete(key); ok=0; break; }
            cJSON_AddItemToArray(js,msg);
            cJSON_AddItemToArray(ids,key);
        }
        if (ok) {
            cJSON_AddItemToArray(js,ids); ids=NULL;
            body=cJSON_PrintUnformatted(js);
        }
    }
    free(line); fclose(fp); cJSON_Delete(ids); cJSON_Delete(js);
    _mcaArchiveReadUnlock();
    return body ? _mcaWebSendDataWithContentType(connection,body,strlen(body),"application/json",1) : MHD_NO;
}
