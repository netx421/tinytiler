#include "server.h"
#include "view.h"
#include "util.h"

#include <stdlib.h>
#include <wlr/backend/multi.h>
#include <wlr/backend/libinput.h>
#include <wlr/backend/drm.h>
#include <wlr/render/allocator.h>
#include <wlr/types/wlr_output.h>
#include <wlr/types/wlr_input_device.h>
#include <wlr/types/wlr_keyboard.h>
#include <xkbcommon/xkbcommon.h>

extern void input_setup(struct tinytiler_server *srv);
struct tinytiler_view *view_create(struct tinytiler_server *srv, struct wlr_xdg_surface *xdg, struct wlr_scene_tree *parent);

static void handle_new_output(struct wl_listener *listener, void *data) {
    struct tinytiler_server *srv = wl_container_of(listener, srv, new_output);
    struct wlr_output *output = data;

    if (!wlr_output_init_render(output, srv->allocator, srv->renderer)) {
        wlr_log(WLR_ERROR, "Failed to init output render");
        return;
    }

    struct wlr_output_state state;
    wlr_output_state_init(&state);
    wlr_output_state_set_enabled(&state, true);

    const struct wlr_output_mode *mode = NULL;
    wl_list_for_each(mode, &output->modes, link) {
        // pick last (often highest); good enough for now
    }
    if (!wl_list_empty(&output->modes)) {
        mode = wl_container_of(output->modes.prev, mode, link);
        wlr_output_state_set_mode(&state, mode);
    }

    wlr_output_commit_state(output, &state);
    wlr_output_state_finish(&state);

    wlr_output_layout_add_auto(srv->output_layout, output);

    // Scene output
    struct wlr_scene_output *scene_output = wlr_scene_output_create(srv->scene, output);
    (void)scene_output;

    wlr_log(WLR_INFO, "New output added");
    server_arrange(srv);
}

static void handle_new_xdg_surface(struct wl_listener *listener, void *data) {
    struct tinytiler_server *srv = wl_container_of(listener, srv, new_xdg_surface);
    struct wlr_xdg_surface *xdg = data;

    if (xdg->role != WLR_XDG_SURFACE_ROLE_TOPLEVEL) return;

    view_create(srv, xdg, srv->scene_root);
}

static void handle_request_cursor(struct wl_listener *listener, void *data) {
    struct tinytiler_server *srv = wl_container_of(listener, srv, request_cursor);
    struct wlr_seat_pointer_request_set_cursor_event *ev = data;

    if (!srv->seat) return;
    // only allow if client has pointer focus
    if (srv->seat->pointer_state.focused_client == ev->seat_client) {
        wlr_cursor_set_surface(srv->cursor, ev->surface, ev->hotspot_x, ev->hotspot_y);
    }
}

void server_focus_view(struct tinytiler_server *srv, struct tinytiler_view *view) {
    if (!view || !view->mapped) return;
    srv->focused = view;

    struct wlr_xdg_toplevel *tl = view->xdg->toplevel;
    if (tl) wlr_xdg_toplevel_set_activated(tl, true);

    // set keyboard focus
    struct wlr_surface *surface = view->xdg->surface;
    wlr_seat_keyboard_notify_enter(srv->seat, surface, NULL, 0, NULL);
}

static void set_view_visible(struct tinytiler_view *v, bool vis) {
    if (!v->scene_tree) return;
    wlr_scene_node_set_enabled(&v->scene_tree->node, vis);
}

void server_arrange(struct tinytiler_server *srv) {
    // Find output size from layout bounding box
    struct wlr_box box;
    wlr_output_layout_get_box(srv->output_layout, NULL, &box);
    int ow = box.width > 0 ? box.width : 1280;
    int oh = box.height > 0 ? box.height : 720;

    // Tiling: master/stack for current workspace
    // Collect visible mapped views
    int count = 0;
    for (struct tinytiler_view *v = srv->views; v; v = v->next) {
        bool vis = v->mapped && (v->workspace == srv->current_ws);
        set_view_visible(v, vis);
        if (vis) count++;
    }
    if (count == 0) return;

    int x = GAP_PX, y = GAP_PX + 0; // bar later; keep y=GAP_PX for now
    int w = ow - 2*GAP_PX;
    int h = oh - 2*GAP_PX;

    int master_w = (count == 1) ? w : (int)(w * srv->master_ratio);
    int stack_w  = w - master_w - GAP_PX;

    // Place first visible as master, rest stacked
    int i = 0;
    int stack_n = count - 1;
    int stack_y = y;
    int stack_h_each = (stack_n > 0) ? (h - GAP_PX * (stack_n - 1)) / stack_n : 0;

    for (struct tinytiler_view *v = srv->views; v; v = v->next) {
        if (!(v->mapped && v->workspace == srv->current_ws)) continue;

        if (i == 0) {
            wlr_scene_node_set_position(&v->scene_tree->node, x, y);
            // Let xdg auto size to output; wlroots scene handles damage/clip
        } else {
            int sx = x + master_w + GAP_PX;
            int sy = stack_y + (i-1) * (stack_h_each + GAP_PX);
            wlr_scene_node_set_position(&v->scene_tree->node, sx, sy);
        }
        i++;
    }
}

bool server_init(struct tinytiler_server *srv) {
    srv->display = wl_display_create();
    if (!srv->display) return false;

    wlr_log_init(WLR_INFO, NULL);

    struct wl_event_loop *loop = wl_display_get_event_loop(srv->display);
    srv->backend = wlr_backend_autocreate(loop, NULL);

    if (!srv->backend) return false;

    srv->renderer = wlr_renderer_autocreate(srv->backend);
    if (!srv->renderer) return false;

    srv->allocator = wlr_allocator_autocreate(srv->backend, srv->renderer);
    if (!srv->allocator) return false;

    srv->output_layout = wlr_output_layout_create(srv->display);


    srv->scene = wlr_scene_create();
    srv->scene_root = wlr_scene_tree_create(&srv->scene->tree);

    srv->xdg_shell = wlr_xdg_shell_create(srv->display, 3);


    srv->current_ws = 0;
    srv->master_ratio = DEFAULT_MASTER_RATIO;

    srv->new_output.notify = handle_new_output;
    wl_signal_add(&srv->backend->events.new_output, &srv->new_output);

    srv->new_xdg_surface.notify = handle_new_xdg_surface;
    wl_signal_add(&srv->xdg_shell->events.new_surface, &srv->new_xdg_surface);

    input_setup(srv);

    srv->request_cursor.notify = handle_request_cursor;
    wl_signal_add(&srv->seat->events.request_set_cursor, &srv->request_cursor);

    return true;
}
