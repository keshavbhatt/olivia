#!/usr/bin/env bash
# Runs the gallery, or the tests, against the kf6-core24 runtime snap.
#
#   scripts/dev-run.sh                 # open the gallery
#   scripts/dev-run.sh --ctest [args]  # run the tests (their environment is set by CMake)
#   scripts/dev-run.sh -- --some-flag  # pass arguments to the gallery
#
# Headless grab:
#   QT_QPA_PLATFORM=offscreen KSTYLE_DEBUG_THEME=dark KSTYLE_DEBUG_MOOD=stage \
#   KSTYLE_DEBUG_BRAND=omnidict KSTYLE_DEBUG_FONT_PT=13 KSTYLE_DEBUG_WINDOW_SIZE=1024x640 \
#   KSTYLE_DEBUG_GRAB=/tmp/gallery.png scripts/dev-run.sh
set -euo pipefail

DIR="$(cd "$(dirname "$0")/.." && pwd)"
BUILD="${KSTYLE_BUILD_DIR:-$DIR/build}"

# shellcheck source=scripts/snap-runtime-env.sh
source "$DIR/scripts/snap-runtime-env.sh"

[ -d "$KSTYLE_RT/usr/lib/x86_64-linux-gnu" ] || {
    echo "kf6-core24 runtime snap missing: sudo snap install kf6-core24" >&2; exit 1; }

if [ "${1:-}" = "--ctest" ]; then
    cd "$BUILD"
    exec /snap/cmake/current/bin/ctest --output-on-failure "${@:2}"
fi

kstyle_prepare_runtime_farm "$BUILD"
kstyle_export_runtime_env "$BUILD"

[ "${1:-}" = "--" ] && shift
cd "$DIR"
exec "$BUILD/gallery/ktechpit-style-gallery" "$@"
