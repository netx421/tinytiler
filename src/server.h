#pragma once
#include <stdbool.h>
#include <wayland-server-core.h>

#include <wlr/backend.h>
#include <wlr/render/wlr_renderer.h>
#include <wlr/types/wlr_output_layout.h>
#include <wlr/types/wlr_xdg_shell.h>
#include <wlr/types/wlr_seat.h>
#include <wlr/types/wlr_cursor.h>
#include <wlr/types/wlr_xcursor_manager.h>
#include <wlr/types/wlr_keyboard.h>
#include <wlr/types/wlr_scene.h>
#include <wlr/util/log.h>

#include "config.h"

struct tinytiler_view;

struct tinytiler_server {
    struct wl_display *display;
    struct wlr_backend *backend;
    struct wlr_renderer *renderer;
    struct wlr_allocator *allocator;

    struct wlr_output_layout *output_layout;

    struct wlr_scene *scene;
    struct wlr_scene_tree *scene_root;

    struct wlr_xdg_shell *xdg_shell;

    struct wlr_seat *seat;
    struct wlr_cursor *cursor;
    struct wlr_xcursor_manager *xcursor_mgr;

    // List of views
    struct tinytiler_view *views;
    struct tinytiler_view *focused;

    int current_ws;
    float master_ratio;

    // listeners
    struct wl_listener new_input;
    void *keyboards; // points to struct tiny_keyboard list (kept opaque here)
    struct wl_listener new_output;
    struct wl_listener new_xdg_surface;
    struct wl_listener request_cursor;

    // input listeners (cursor + keyboards are in input.c)
};

void server_focus_view(struct tinytiler_server *srv, struct tinytiler_view *view);
void server_arrange(struct tinytiler_server *srv);
