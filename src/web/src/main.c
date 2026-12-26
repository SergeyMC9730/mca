// Distributed under the Boost Software License, Version 1.0.
#include <mcoc/web.h>
#include <arpa/inet.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static long setting(const char *name, long fallback, long min, long max) {
    const char *text=getenv(name);
    if (!text) return fallback;
    char *end; errno=0;
    long value=strtol(text,&end,10);
    if (errno || end==text || *end || value<min || value>max) {
        fprintf(stderr,"invalid %s (expected %ld..%ld)\n",name,min,max);
        return -1;
    }
    return value;
}
int main(void) {
    long port=setting("MCA_PORT",8888,1,65535);
    long workers=setting("MCA_WEB_WORKERS",2,1,64);
    if (port<0 || workers<0) return 1;
    struct sockaddr_in addr={.sin_family=AF_INET,.sin_port=htons((uint16_t)port)};
    const char *host=getenv("MCA_BIND_ADDRESS");
    if (host && inet_pton(AF_INET,host,&addr.sin_addr)!=1) {
        fprintf(stderr,"invalid IPv4 MCA_BIND_ADDRESS\n"); return 1;
    }
    srand(time(NULL));
    struct MHD_OptionItem options[4];
    size_t n=0;
    if (workers>1) options[n++]=(struct MHD_OptionItem){MHD_OPTION_THREAD_POOL_SIZE,workers,NULL};
    options[n++]=(struct MHD_OptionItem){MHD_OPTION_SOCK_ADDR,0,&addr};
    options[n++]=(struct MHD_OptionItem){MHD_OPTION_END,0,NULL};
    struct MHD_Daemon *daemon=MHD_start_daemon(MHD_USE_AUTO_INTERNAL_THREAD,(uint16_t)port,
        NULL,NULL,&_mcaMhdAnswer,NULL,MHD_OPTION_ARRAY,options,
        MHD_OPTION_NOTIFY_COMPLETED,_mcaRequestCompleted,NULL,MHD_OPTION_END);
    if (!daemon) { fprintf(stderr,"cannot start mhd\n"); return 1; }
    getchar();
    MHD_stop_daemon(daemon);
    return 0;
}
