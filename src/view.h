#pragma once
#include <wayland-server-core.h>
#include <wlr/types/wlr_xdg_shell.h>
#include <wlr/types/wlr_scene.h>

struct tinytiler_server;

struct tinytiler_view {
    struct tinytiler_server *server;

    struct wlr_xdg_surface *xdg;
    struct wlr_scene_tree *scene_tree;

    int workspace;
    bool mapped;

    struct tinytiler_view *next;

    struct wl_listener map;
    struct wl_listener unmap;
    struct wl_listener destroy;
};
