
//          Sergei Baigerov 2025.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE.txt or copy at
//          https://www.boost.org/LICENSE_1_0.txt)

#include <fightable/filesystem.h>
#include <mcoc/web.h>
#include <microhttpd.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#define PORT 8888

int main() {
    // do not copy for now - it makes empty database.json in two locations
    // _fFsFileCopy("output/database.json", "web/database.json");

    srand(time(0));

    struct MHD_Daemon *daemon;
    daemon = MHD_start_daemon (MHD_USE_AUTO_INTERNAL_THREAD, PORT, NULL, NULL, &_mcaMhdAnswer, NULL, MHD_OPTION_THREAD_POOL_SIZE, 8, MHD_OPTION_NOTIFY_COMPLETED, _mcaRequestCompleted, NULL, MHD_OPTION_END);
    if (NULL == daemon) {
        
        printf("cannot start mhd\n");
        return 1;
    }
    getchar();
    MHD_stop_daemon (daemon);
    return 0;
}
