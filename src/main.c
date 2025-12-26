#define _POSIX_C_SOURCE 200809L
#include <stdlib.h>
#include <stdio.h>

#include "server.h"


bool server_init(struct tinytiler_server *srv);

int main(void) {
    struct tinytiler_server srv = {0};

    if (!server_init(&srv)) {
        fprintf(stderr, "tinytiler: failed to init\n");
        return 1;
    }

    const char *socket = wl_display_add_socket_auto(srv.display);
    if (!socket) {
        fprintf(stderr, "tinytiler: failed to create wayland socket\n");
        return 1;
    }
    setenv("WAYLAND_DISPLAY", socket, 1);

    if (!wlr_backend_start(srv.backend)) {
        fprintf(stderr, "tinytiler: failed to start backend\n");
        wl_display_destroy(srv.display);
        return 1;
    }

    wlr_log(WLR_INFO, "tinytiler running on WAYLAND_DISPLAY=%s", socket);
    wl_display_run(srv.display);

    wl_display_destroy(srv.display);
    return 0;
}
