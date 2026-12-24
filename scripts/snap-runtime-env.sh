#!/usr/bin/env bash
# Sourced by dev-build.sh and dev-run.sh. Provides:
#   OLIVIA_RT                          root of the kf6-core24 runtime snap
#   olivia_prepare_core24_farm <build-dir>
#   olivia_runtime_lib_path    <build-dir>
#   olivia_export_runtime_env  <build-dir>
#
# A dev build compiles against the kde-qt6-core24-sdk snap and runs against the kf6-core24 snap:
# the Qt the shipped snap uses. The host's glibc and C++ runtime stay in charge, since the host
# compiler built the code.

OLIVIA_RT=/snap/kf6-core24/current
OLIVIA_CORE24_LIB=/snap/core24/current/usr/lib/x86_64-linux-gnu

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
        ln -sf "$f" "$farm/$b"
    done
}

olivia_runtime_lib_path() {
    local rt="$OLIVIA_RT/usr/lib/x86_64-linux-gnu"
    echo "$rt:$rt/libproxy:$rt/pulseaudio:$1/core24-libs"
}

olivia_export_runtime_env() {
    export LD_LIBRARY_PATH
    LD_LIBRARY_PATH="$(olivia_runtime_lib_path "$1")${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
    export QT_PLUGIN_PATH="$OLIVIA_RT/usr/lib/x86_64-linux-gnu/qt6/plugins"
    # This Qt logs to journald when stderr is not a terminal; dev runs want plain stderr.
    export QT_FORCE_STDERR_LOGGING=1
}
