#!/usr/bin/env bash
# Sourced by dev-build.sh and dev-run.sh. Provides:
#   OLIVIA_RT                          root of the kf6-core24 runtime snap
#   olivia_prepare_core24_farm <build-dir>
#   olivia_runtime_lib_path    <build-dir>
#   olivia_find_host_player    <build-dir>   sets OLIVIA_HOST_LIBMPV and the player farm
#   olivia_export_runtime_env  <build-dir>
#
# A dev build compiles against the kde-qt6-core24-sdk snap and runs against the kf6-core24 snap:
# the Qt the shipped snap uses. The host's glibc and C++ runtime stay in charge, since the host
# compiler built the code.

OLIVIA_RT=/snap/kf6-core24/current
OLIVIA_CORE24_LIB=/snap/core24/current/usr/lib/x86_64-linux-gnu
# The host libraries the host's libmpv needs newer than the runtime has them.
OLIVIA_PLAYER_HOST_LIBS="libssl.so.3 libcrypto.so.3 libssh2.so.1 libva.so.2 libass.so.9 libfontconfig.so.1"

# Some runtime libraries need Ubuntu base libraries the host may lack: link them from the core24
# base snap, leaving out the glibc family and the C++ runtime.
olivia_prepare_core24_farm() {
    local farm="$1/core24-libs" f b
    mkdir -p "$farm"
    for f in "$OLIVIA_CORE24_LIB"/*.so*; do
        b="$(basename "$f")"
        case "$b" in
            libc.so*|libm.so*|libmvec.so*|libpthread.so*|libdl.so*|librt.so*|ld-linux*|\
            libresolv.so*|libnsl.so*|libnss_*|libanl.so*|libutil.so*|libBrokenLocale.so*|\
            libthread_db.so*|libstdc++.so*|libgcc_s.so*) continue ;;
        esac
        # Another run may be reading a link that is there.
        [ "$farm/$b" -ef "$f" ] || ln -sf "$f" "$farm/$b"
    done
}

olivia_runtime_lib_path() {
    local rt="$OLIVIA_RT/usr/lib/x86_64-linux-gnu"
    local path="$rt:$rt/libproxy:$rt/pulseaudio:$1/core24-libs"
    if [ -d "$1/player-libs" ]; then
        path="$1/player-libs:$path"
    fi
    echo "$path"
}

# The player library of a dev run is the host's libmpv (the snap will carry its own). It was
# built against host libraries newer than the runtime's; those few come first, from a farm.
# OLIVIA_LIBMPV set by the caller wins.
olivia_find_host_player() {
    local farm="$1/player-libs" player dir lib
    if [ -n "${OLIVIA_LIBMPV:-}" ]; then
        rm -rf "$farm"
        OLIVIA_HOST_LIBMPV="$OLIVIA_LIBMPV"
        return 0
    fi
    player="$(env -u LD_LIBRARY_PATH /sbin/ldconfig -p \
        | awk '/libmpv\.so\.2 .*x86-64/ && !path { path = $NF } END { print path }')"
    OLIVIA_HOST_LIBMPV="$player"
    if [ -z "$player" ]; then
        rm -rf "$farm"
        echo "libmpv is not installed on this computer: playing and its test are skipped" >&2
        return 0
    fi
    dir="$(dirname "$player")"
    mkdir -p "$farm"
    for lib in $OLIVIA_PLAYER_HOST_LIBS; do
        [ ! -e "$dir/$lib" ] || [ "$farm/$lib" -ef "$dir/$lib" ] || ln -sf "$dir/$lib" "$farm/$lib"
    done
}

olivia_export_runtime_env() {
    export LD_LIBRARY_PATH
    LD_LIBRARY_PATH="$(olivia_runtime_lib_path "$1")${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
    export QT_PLUGIN_PATH="$OLIVIA_RT/usr/lib/x86_64-linux-gnu/qt6/plugins"
    export SPA_PLUGIN_DIR="$OLIVIA_RT/usr/lib/x86_64-linux-gnu/spa-0.2"
    export PIPEWIRE_MODULE_DIR="$OLIVIA_RT/usr/lib/x86_64-linux-gnu/pipewire-0.3"
    # This Qt logs to journald when stderr is not a terminal; dev runs want plain stderr.
    export QT_FORCE_STDERR_LOGGING=1
    # Programs the app starts must not load these libraries: the app takes them out again.
    export OLIVIA_DEV_RUN=1
    if [ -n "${OLIVIA_HOST_LIBMPV:-}" ]; then
        export OLIVIA_LIBMPV="$OLIVIA_HOST_LIBMPV"
    fi
}
