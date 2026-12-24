#!/usr/bin/env bash
# Builds the library, the gallery and the tests on the host against the KDE Qt 6.11 snap SDK
# (kde-qt6-core24-sdk), the Qt the apps ship with.
#
#   scripts/dev-build.sh            # RelWithDebInfo into ./build
#   scripts/dev-build.sh --tests    # also run the tests afterwards
#   KSTYLE_JOBS=4 scripts/dev-build.sh
#   KSTYLE_CMAKE_ARGS="-DKSTYLE_WERROR=ON" scripts/dev-build.sh
set -euo pipefail

DIR="$(cd "$(dirname "$0")/.." && pwd)"
SDK=/snap/kde-qt6-core24-sdk/current
SDK_LIB="$SDK/usr/lib/x86_64-linux-gnu"
BUILD="${KSTYLE_BUILD_DIR:-$DIR/build}"
CMAKE=/snap/cmake/current/bin/cmake

# shellcheck source=scripts/snap-runtime-env.sh
source "$DIR/scripts/snap-runtime-env.sh"

if [ ! -d "$SDK_LIB/cmake/Qt6" ]; then
    echo "Qt SDK snap missing: sudo snap install kde-qt6-core24-sdk" >&2; exit 1
fi
if [ ! -x "$CMAKE" ]; then
    echo "cmake snap missing: sudo snap install cmake --classic" >&2; exit 1
fi
if [ ! -d "$KSTYLE_RT/usr/lib/x86_64-linux-gnu" ]; then
    echo "kf6-core24 runtime snap missing (needed to run and test): sudo snap install kf6-core24" >&2; exit 1
fi

kstyle_prepare_runtime_farm "$BUILD"

# The SDK's own build tools (moc, rcc) need the SDK's libraries; a few libraries those need are
# not on every host: link just the missing ones from core24 or the runtime snap.
sdk_path="$SDK_LIB:$SDK_LIB/libproxy"
build_libs="$BUILD/build-libs"
mkdir -p "$build_libs"
missing="$(for tool in "$SDK"/usr/bin/qt6/* "$SDK"/usr/lib/qt6/libexec/*; do
    [ -x "$tool" ] && LD_LIBRARY_PATH="$sdk_path" ldd "$tool" 2>/dev/null
done | awk '/=> not found/ {print $1}' | sort -u)"
for lib in $missing; do
    for from in "$KSTYLE_CORE24_BASE" "$KSTYLE_RT/usr/lib/x86_64-linux-gnu"; do
        if [ -e "$from/$lib" ]; then
            ln -sf "$from/$lib" "$build_libs/$lib"
            break
        fi
    done
done
export LD_LIBRARY_PATH="$sdk_path:$build_libs${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"

read -r -a EXTRA_ARGS <<< "${KSTYLE_CMAKE_ARGS:-}"
"$CMAKE" -S "$DIR" -B "$BUILD" -G Ninja \
    -U 'Qt6*Tools_DIR' \
    -DCMAKE_BUILD_TYPE="${KSTYLE_BUILD_TYPE:-RelWithDebInfo}" \
    -DCMAKE_PREFIX_PATH="$SDK_LIB/cmake;$SDK/usr" \
    -DQt6_DIR="$SDK_LIB/cmake/Qt6" \
    -DCMAKE_EXE_LINKER_FLAGS="-Wl,-rpath-link,$SDK_LIB -Wl,--allow-shlib-undefined" \
    -DCMAKE_EXPORT_COMPILE_COMMANDS=ON \
    -DKSTYLE_SNAP_RUNTIME="$KSTYLE_RT" \
    -DKSTYLE_SNAP_RUNTIME_LIB_PATH="$(kstyle_runtime_lib_path "$BUILD")" \
    "${EXTRA_ARGS[@]}"
"$CMAKE" --build "$BUILD" -j"${KSTYLE_JOBS:-6}" ${KSTYLE_BUILD_ARGS:-}

ln -sf "$BUILD/compile_commands.json" "$DIR/compile_commands.json"

if [ "${1:-}" = "--tests" ]; then
    "$DIR/scripts/dev-run.sh" --ctest
fi
