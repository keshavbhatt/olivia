#!/usr/bin/env bash
# Runs the popup tests on a real Wayland compositor: a private, virtual KWin on its own session
# bus, so the desktop in use is not touched. Wayland places popups itself, which the offscreen
# platform of the normal test run cannot show.
#
#   scripts/test-on-wayland.sh            # after scripts/dev-build.sh
set -euo pipefail
DIR="$(cd "$(dirname "$0")/.." && pwd)"
BUILD="${KSTYLE_BUILD_DIR:-$DIR/build}"
command -v kwin_wayland >/dev/null || { echo "kwin_wayland is not installed" >&2; exit 1; }
WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT
grep 'set_tests_properties("tst_popups"' "$BUILD/tests/CTestTestfile.cmake" |
    grep -o 'ENVIRONMENT "[^"]*"' | sed 's/^ENVIRONMENT "//; s/"$//' > "$WORK/env"
cat > "$WORK/run" <<RUN
#!/usr/bin/env bash
IFS=';'; for kv in \$(cat "$WORK/env"); do export "\$kv"; done; unset IFS
export QT_QPA_PLATFORM=wayland
"$BUILD/tests/tst_popups" > "$WORK/out" 2>&1
echo \$? > "$WORK/code"
RUN
chmod +x "$WORK/run"
timeout 150 dbus-run-session -- kwin_wayland --virtual --no-lockscreen --socket "kstyle-test-$$" \
    --width 1280 --height 800 --exit-with-session "$WORK/run" > "$WORK/kwin.log" 2>&1 || true
grep -E '^(PASS|FAIL|   Actual|   Expected|   Loc|Totals)' "$WORK/out" || cat "$WORK/kwin.log"
exit "$(cat "$WORK/code" 2>/dev/null || echo 1)"
