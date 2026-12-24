#!/usr/bin/env bash
# Runs the dev build against the kf6-core24 runtime snap: the libraries the shipped snap uses.
#
#   scripts/dev-run.sh --ctest [ctest args]   # the tests (their environment is set by CMake)
#   scripts/dev-run.sh [--] [args]            # the app, e.g. scripts/dev-run.sh -- --profile scratch
set -euo pipefail

DIR="$(cd "$(dirname "$0")/.." && pwd)"
BUILD="${OLIVIA_BUILD_DIR:-$DIR/build/app}"

# shellcheck source=scripts/snap-runtime-env.sh
source "$DIR/scripts/snap-runtime-env.sh"

[ -d "$OLIVIA_RT/usr/lib/x86_64-linux-gnu" ] || {
    echo "kf6-core24 runtime snap missing: sudo snap install kf6-core24" >&2; exit 1; }
[ -x "$BUILD/bin/olivia" ] || {
    echo "no build in $BUILD: run scripts/dev-build.sh first" >&2; exit 1; }

if [ "${1:-}" = "--ctest" ]; then
    cd "$BUILD"
    exec /snap/cmake/current/bin/ctest --output-on-failure "${@:2}"
fi

olivia_prepare_core24_farm "$BUILD"
olivia_find_host_player "$BUILD"
olivia_export_runtime_env "$BUILD"

if [ "${1:-}" = "--" ]; then
    shift
fi
exec "$BUILD/bin/olivia" "$@"
