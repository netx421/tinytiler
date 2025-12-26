#include "view.h"
#include "server.h"

#include <stdlib.h>

static void view_handle_map(struct wl_listener *listener, void *data) {
    (void)data;
    struct tinytiler_view *view = wl_container_of(listener, view, map);
    view->mapped = true;

    // focus newly mapped view
    server_focus_view(view->server, view);
    server_arrange(view->server);
}

static void view_handle_unmap(struct wl_listener *listener, void *data) {
    (void)data;
    struct tinytiler_view *view = wl_container_of(listener, view, unmap);
    view->mapped = false;

    if (view->server->focused == view) view->server->focused = NULL;
    server_arrange(view->server);
}

static void view_handle_destroy(struct wl_listener *listener, void *data) {
    (void)data;
    struct tinytiler_view *view = wl_container_of(listener, view, destroy);
    struct tinytiler_server *srv = view->server;

    // unlink from list
    struct tinytiler_view **pp = &srv->views;
    while (*pp && *pp != view) pp = &(*pp)->next;
    if (*pp == view) *pp = view->next;

    if (srv->focused == view) srv->focused = NULL;

    wl_list_remove(&view->map.link);
    wl_list_remove(&view->unmap.link);
    wl_list_remove(&view->destroy.link);

    free(view);
    server_arrange(srv);
}

struct tinytiler_view *view_create(struct tinytiler_server *srv, struct wlr_xdg_surface *xdg, struct wlr_scene_tree *parent) {
    struct tinytiler_view *view = calloc(1, sizeof(*view));
    view->server = srv;
    view->xdg = xdg;
    view->workspace = srv->current_ws;
    view->mapped = false;

    view->scene_tree = wlr_scene_tree_create(parent);
    wlr_scene_xdg_surface_create(view->scene_tree, xdg);

    view->map.notify = view_handle_map;
    wl_signal_add(&xdg->surface->events.map, &view->map);


    view->unmap.notify = view_handle_unmap;
    wl_signal_add(&xdg->surface->events.unmap, &view->unmap);


    view->destroy.notify = view_handle_destroy;
    wl_signal_add(&xdg->events.destroy, &view->destroy);

    // push into list
    view->next = srv->views;
    srv->views = view;

    return view;
}
