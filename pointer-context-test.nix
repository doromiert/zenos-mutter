{ pkgs, mutter }:
let python = pkgs.python3.withPackages (ps: [ ps.pygobject3 ]);
in pkgs.runCommand "mutter-pointer-context-test" {
  nativeBuildInputs = [ pkgs.stdenv.cc pkgs.wayland-scanner pkgs.pkg-config pkgs.dbus python ];
  buildInputs = [ pkgs.wayland ];
} ''
  for item in xdg-shell pointer-constraints; do
    if test "$item" = xdg-shell; then
      protocol=${pkgs.wayland-protocols}/share/wayland-protocols/stable/xdg-shell/xdg-shell.xml
    else
      protocol=${pkgs.wayland-protocols}/share/wayland-protocols/unstable/pointer-constraints/pointer-constraints-unstable-v1.xml
    fi
    wayland-scanner client-header "$protocol" "$item.h"
    wayland-scanner private-code "$protocol" "$item.c"
  done
  $CC -I. ${./tests/pointer-lock-client.c} xdg-shell.c pointer-constraints.c \
    $(pkg-config --cflags --libs wayland-client) -o lock-client
  export HOME="$TMPDIR/home" XDG_CONFIG_HOME="$TMPDIR/config" XDG_CACHE_HOME="$TMPDIR/cache"
  export XDG_DATA_HOME="$TMPDIR/data" XDG_STATE_HOME="$TMPDIR/state" XDG_RUNTIME_DIR="$TMPDIR/runtime"
  mkdir -p "$HOME" "$XDG_RUNTIME_DIR"; chmod 700 "$XDG_RUNTIME_DIR"
  export GSETTINGS_BACKEND=memory WAYLAND_DISPLAY=mouse-gate-test
  export LIBGL_ALWAYS_SOFTWARE=1 LIBGL_DRIVERS_PATH=${pkgs.mesa}/lib/dri
  export __EGL_VENDOR_LIBRARY_FILENAMES=${pkgs.mesa}/share/glvnd/egl_vendor.d/50_mesa.json
  export POINTER_TEST_MUTTER=${mutter}/bin/mutter POINTER_TEST_CLIENT="$PWD/lock-client"
  export POINTER_TEST_OUTPUT="$out"
  dbus-run-session --config-file=${pkgs.dbus}/share/dbus-1/session.conf -- python3 -B ${./tests/pointer-context.py}
''
