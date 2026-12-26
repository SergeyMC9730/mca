// Distributed under the Boost Software License, Version 1.0.
#include <mcoc/web.h>
#include <mcoc/live.h>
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

static void usage(FILE *out) {
    fprintf(out,
        "usage: mca-web [--logfile FILE --format FMT] [--timezone HOURS] [--dst] [--poll-ms N]\n"
        "       mca-web FILE FMT\n"
        "\n"
        "Serves an existing archive from ./output and ./web. With --logfile, imports complete lines\n"
        "from the saved byte in output/database.json (or the current end if absent) and keeps\n"
        "tailing and updating the archive in realtime. FMT is weechat, irssi, znc\n"
        "or znc-b. --timezone is the source timezone offset in hours (default 0); --dst enables\n"
        "the IRC DST adjustment. Website live updates remain off until enabled by the visitor.\n");
}

static int parse_int(const char *s, long min, long max, long *out) {
    char *end = NULL;
    errno = 0;
    long v = strtol(s, &end, 10);
    if (errno || end == s || *end || v < min || v > max) return -1;
    *out = v;
    return 0;
}

int main(int argc, char **argv) {
    long port=setting("MCA_PORT",8888,1,65535);
    long workers=setting("MCA_WEB_WORKERS",2,1,64);
    if (port<0 || workers<0) return 1;
    const char *logfile = NULL, *format = NULL;
    int timezone = 0;
    unsigned char dst = 0;
    unsigned poll_ms = 1000;

    if (argc == 3 && argv[1][0] != '-') {
        logfile = argv[1];
        format = argv[2];
    } else {
        for (int i = 1; i < argc; ++i) {
            const char *a = argv[i];
            if (!strcmp(a, "--help") || !strcmp(a, "-h")) { usage(stdout); return 0; }
            if (!strcmp(a, "--dst")) { dst = 1; continue; }
            if (!strcmp(a, "--logfile") || !strcmp(a, "--format") || !strcmp(a, "--timezone") || !strcmp(a, "--poll-ms")) {
                if (i + 1 >= argc) { usage(stderr); return 2; }
                const char *v = argv[++i];
                if (!strcmp(a, "--logfile")) logfile = v;
                else if (!strcmp(a, "--format")) format = v;
                else if (!strcmp(a, "--timezone")) {
                    long n;
                    if (parse_int(v, -24, 24, &n)) { fprintf(stderr, "invalid timezone\n"); return 2; }
                    timezone = (int)n;
                } else {
                    long n;
                    if (parse_int(v, 100, 600000, &n)) { fprintf(stderr, "invalid poll interval (100..600000 ms)\n"); return 2; }
                    poll_ms = (unsigned)n;
                }
                continue;
            }
            fprintf(stderr, "unknown option: %s\n", a);
            usage(stderr);
            return 2;
        }
    }
    if (!!logfile != !!format) {
        fprintf(stderr, "realtime needs both --logfile and --format\n");
        usage(stderr);
        return 2;
    }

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

    struct mca_live_config cfg = {
        .logfile = logfile, .format = format, .timezone_offset = timezone,
        .enable_dst = dst, .poll_ms = poll_ms
    };
    if (logfile && _mcaLiveStart(&cfg) != 0) return 1;

    struct MHD_Daemon *daemon=MHD_start_daemon(MHD_USE_AUTO_INTERNAL_THREAD,(uint16_t)port,
        NULL,NULL,&_mcaMhdAnswer,NULL,MHD_OPTION_ARRAY,options,
        MHD_OPTION_NOTIFY_COMPLETED,_mcaRequestCompleted,NULL,MHD_OPTION_END);
    if (!daemon) {
        _mcaLiveStop();
        fprintf(stderr,"cannot start mhd\n");
        return 1;
    }
    getchar();
    MHD_stop_daemon(daemon);
    _mcaLiveStop();
    return 0;
}
