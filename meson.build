project('tinytiler', 'c',
  version: '0.1.0',
  default_options: ['warning_level=2', 'c_std=c11'])

add_project_arguments('-DWLR_USE_UNSTABLE', language: 'c')

wlroots_sp = subproject('wlroots', default_options: [
  'xwayland=disabled',
  'examples=false',
])

wlroots = wlroots_sp.get_variable('wlroots')

wlr_protos = dependency('wayland-protocols', required: true)
wayland_client = dependency('wayland-client', required: true)
xkbcommon = dependency('xkbcommon', required: true)

inc = include_directories('src')

# These two are IMPORTANT:
# - wlroots headers
# - generated protocol headers (xdg-shell-protocol.h etc.)
wlroots_inc = include_directories('subprojects/wlroots/include')
wlroots_proto = include_directories('subprojects/wlroots/protocol')

executable('tinytiler',
  [
    'src/main.c',
    'src/server.c',
    'src/input.c',
    'src/view.c',
    'src/util.c',
  ],
  include_directories: [inc, wlroots_inc, wlroots_proto],
  dependencies: [wlroots, wlr_protos, wayland_client, xkbcommon],
  install: true)
