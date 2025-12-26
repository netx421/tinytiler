#include "server.h"
#include "view.h"
#include "util.h"

#include <stdlib.h>
#include <xkbcommon/xkbcommon.h>

#include <wlr/types/wlr_input_device.h>
#include <wlr/types/wlr_keyboard.h>
#include <wlr/types/wlr_pointer.h>
#include <wlr/backend.h>

struct tiny_keyboard {
    struct tinytiler_server *server;
    struct wlr_keyboard *wlr;

    struct wl_listener modifiers;
    struct wl_listener key;
    struct wl_listener destroy;

    struct tiny_keyboard *next;
};

static void keyboard_handle_modifiers(struct wl_listener *listener, void *data) {
    (void)data;
    struct tiny_keyboard *kbd = wl_container_of(listener, kbd, modifiers);
    wlr_seat_set_keyboard(kbd->server->seat, kbd->wlr);
    wlr_seat_keyboard_notify_modifiers(kbd->server->seat, &kbd->wlr->modifiers);
}

static void keyboard_handle_key(struct wl_listener *listener, void *data) {
    struct tiny_keyboard *kbd = wl_container_of(listener, kbd, key);
    struct tinytiler_server *srv = kbd->server;

    struct wlr_keyboard_key_event *ev = data;
    bool pressed = (ev->state == WL_KEYBOARD_KEY_STATE_PRESSED);

    wlr_seat_set_keyboard(srv->seat, kbd->wlr);
    wlr_seat_keyboard_notify_key(srv->seat, ev->time_msec, ev->keycode, ev->state);

    if (!pressed) return;

    // translate keycode to keysym
    const xkb_keysym_t *syms;
    int nsyms = xkb_state_key_get_syms(kbd->wlr->xkb_state, ev->keycode + 8, &syms);
    if (nsyms < 1) return;

    uint32_t mods = wlr_keyboard_get_modifiers(kbd->wlr);
    xkb_keysym_t sym = syms[0];

    // Keybinds
    if ((mods & MOD_KEY) && sym == XKB_KEY_Return) { spawn(APP_TERMINAL); return; }
    if ((mods & MOD_KEY) && (sym == XKB_KEY_d || sym == XKB_KEY_D)) { spawn(APP_LAUNCHER); return; }
    if ((mods & MOD_KEY) && (sym == XKB_KEY_e || sym == XKB_KEY_E)) { spawn(APP_MANAGER); return; }

    if ((mods & MOD_KEY) && (sym == XKB_KEY_q || sym == XKB_KEY_Q)) {
        if (srv->focused && srv->focused->xdg && srv->focused->xdg->toplevel) {
            wlr_xdg_toplevel_send_close(srv->focused->xdg->toplevel);
        }
        return;
    }

    if (mods & MOD_KEY) {
        int idx = -1;
        if (sym == XKB_KEY_1) idx = 0;
        if (sym == XKB_KEY_2) idx = 1;
        if (sym == XKB_KEY_3) idx = 2;
        if (sym == XKB_KEY_4) idx = 3;

        if (idx >= 0 && idx < WORKSPACE_COUNT) {
            if (mods & WLR_MODIFIER_SHIFT) {
                if (srv->focused) {
                    srv->focused->workspace = idx;
                    server_arrange(srv);
                }
            } else {
                srv->current_ws = idx;
                server_arrange(srv);
            }
            return;
        }
    }
}

static void keyboard_handle_destroy(struct wl_listener *listener, void *data) {
    (void)data;
    struct tiny_keyboard *kbd = wl_container_of(listener, kbd, destroy);
    struct tinytiler_server *srv = kbd->server;

    // unlink
    struct tiny_keyboard **pp = (struct tiny_keyboard**)&srv->keyboards;
    while (*pp && *pp != kbd) pp = &(*pp)->next;
    if (*pp == kbd) *pp = kbd->next;

    wl_list_remove(&kbd->modifiers.link);
    wl_list_remove(&kbd->key.link);
    wl_list_remove(&kbd->destroy.link);

    free(kbd);
}

static void server_add_keyboard(struct tinytiler_server *srv, struct wlr_input_device *dev) {
    struct wlr_keyboard *kb = wlr_keyboard_from_input_device(dev);

    // basic keymap
    struct xkb_context *ctx = xkb_context_new(XKB_CONTEXT_NO_FLAGS);
    struct xkb_keymap *keymap = xkb_keymap_new_from_names(ctx, NULL, XKB_KEYMAP_COMPILE_NO_FLAGS);
    wlr_keyboard_set_keymap(kb, keymap);

    xkb_keymap_unref(keymap);
    xkb_context_unref(ctx);

    wlr_keyboard_set_repeat_info(kb, 25, 600);

    struct tiny_keyboard *kbd = calloc(1, sizeof(*kbd));
    kbd->server = srv;
    kbd->wlr = kb;

    // prepend
    kbd->next = srv->keyboards;
    srv->keyboards = kbd;

    kbd->modifiers.notify = keyboard_handle_modifiers;
    wl_signal_add(&kb->events.modifiers, &kbd->modifiers);

    kbd->key.notify = keyboard_handle_key;
    wl_signal_add(&kb->events.key, &kbd->key);

    kbd->destroy.notify = keyboard_handle_destroy;
    wl_signal_add(&dev->events.destroy, &kbd->destroy);

    wlr_seat_set_keyboard(srv->seat, kb);
}

static void handle_new_input(struct wl_listener *listener, void *data) {
    struct tinytiler_server *srv = wl_container_of(listener, srv, new_input);
    struct wlr_input_device *dev = data;

    switch (dev->type) {
    case WLR_INPUT_DEVICE_KEYBOARD:
        server_add_keyboard(srv, dev);
        break;
    case WLR_INPUT_DEVICE_POINTER:
        wlr_cursor_attach_input_device(srv->cursor, dev);
        break;
    default:
        break;
    }

    // capabilities
    uint32_t caps = WL_SEAT_CAPABILITY_POINTER;
    if (srv->keyboards) caps |= WL_SEAT_CAPABILITY_KEYBOARD;
    wlr_seat_set_capabilities(srv->seat, caps);
}

void input_setup(struct tinytiler_server *srv) {
    srv->cursor = wlr_cursor_create();
    wlr_cursor_attach_output_layout(srv->cursor, srv->output_layout);

    srv->xcursor_mgr = wlr_xcursor_manager_create(NULL, 24);
    wlr_xcursor_manager_load(srv->xcursor_mgr, 1);
    wlr_cursor_set_xcursor(srv->cursor, srv->xcursor_mgr, "left_ptr");

    srv->seat = wlr_seat_create(srv->display, "seat0");

    srv->new_input.notify = handle_new_input;
    wl_signal_add(&srv->backend->events.new_input, &srv->new_input);
}
