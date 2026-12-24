#!/usr/bin/env bash
# Sourced by dev-build.sh and dev-run.sh. The dev build links against the kde-qt6-core24-sdk snap
# and runs against the kf6-core24 content snap, the libraries a shipped snap uses. The host's
# glibc stays in charge (the content snap carries no libc).

KSTYLE_RT=/snap/kf6-core24/current
KSTYLE_CORE24_BASE=/snap/core24/current/usr/lib/x86_64-linux-gnu

# Some runtime libraries need Ubuntu base libraries the host may lack. Link them from the core24
# base snap, leaving out the glibc family.
kstyle_prepare_runtime_farm() {
    local build="$1"
    local farm="$build/core24-libs"
    mkdir -p "$farm"
    local f b
    for f in "$KSTYLE_CORE24_BASE"/*.so*; do
        b="$(basename "$f")"
        case "$b" in
            libc.so*|libm.so*|libmvec.so*|libpthread.so*|libdl.so*|librt.so*|\
            ld-linux*|libresolv.so*|libnsl.so*|libnss_*|libanl.so*|libutil.so*|\
            libBrokenLocale.so*|libthread_db.so*) continue ;;
        esac
        ln -sf "$f" "$farm/$b"
    done
}

kstyle_runtime_lib_path() {
    local build="$1"
    local rt="$KSTYLE_RT/usr/lib/x86_64-linux-gnu"
    echo "$rt:$rt/libproxy:$build/core24-libs"
}

kstyle_export_runtime_env() {
    local build="$1"
    export LD_LIBRARY_PATH="$(kstyle_runtime_lib_path "$build")${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
    export QT_PLUGIN_PATH="$KSTYLE_RT/usr/lib/x86_64-linux-gnu/qt6/plugins"
    export QT_FORCE_STDERR_LOGGING=1
}
