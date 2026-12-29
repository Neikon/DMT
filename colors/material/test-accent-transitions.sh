#!/bin/sh
# Regression fixture for #76: the pre-dynamic accent baseline must be kept
# across Pastel <-> Material 3 and restored exactly on return to Fixed.
# Runs the real --select/--watch entry points with isolated XDG dirs and a
# stub plasma-apply-colorscheme that applies the requested ColorScheme.
set -u

BIN=${1:?usage: test-accent-transitions.sh <dmt-material-colors> <DMTDark.colors>}
TEMPLATE=${2:?usage: test-accent-transitions.sh <dmt-material-colors> <DMTDark.colors>}

ROOT=$(mktemp -d "${TMPDIR:-/tmp}/dmt-accent-transitions.XXXXXX") || exit 1
cleanup() {
    kill_watchers
    rm -rf "$ROOT"
}
trap cleanup EXIT INT TERM

kill_watchers() {
    if command -v pkill >/dev/null 2>&1; then
        pkill -f -- "$BIN --watch" 2>/dev/null || true
        sleep 1
        pkill -9 -f -- "$BIN --watch" 2>/dev/null || true
    fi
}

export XDG_CONFIG_HOME="$ROOT/config"
export XDG_RUNTIME_DIR="$ROOT/runtime"
export XDG_DATA_HOME="$ROOT/data"
export QT_QPA_PLATFORM=offscreen
export DBUS_SESSION_BUS_ADDRESS="unix:path=$ROOT/no-bus"
export DMT_STUB_LOG="$ROOT/stub.log"
mkdir -p "$XDG_CONFIG_HOME" "$XDG_RUNTIME_DIR" "$XDG_DATA_HOME/color-schemes" "$ROOT/bin" || exit 1
chmod 700 "$XDG_RUNTIME_DIR" || exit 1
cp "$TEMPLATE" "$XDG_DATA_HOME/color-schemes/DMTDark.colors" || exit 1
export PATH="$ROOT/bin:$PATH"

cat > "$ROOT/bin/plasma-apply-colorscheme" <<'STUB'
#!/bin/sh
printf '%s\n' "$*" >> "$DMT_STUB_LOG"
if [ "${DMT_STUB_FAIL:-0}" = 1 ]; then
    exit 1
fi
case "${1:-}" in
    --*) exit 0 ;;
esac
file="$XDG_CONFIG_HOME/kdeglobals"
if [ -f "$file" ]; then
    tmp="$XDG_CONFIG_HOME/.kdeglobals.tmp"
    if grep -q '^ColorScheme=' "$file"; then
        sed "s/^ColorScheme=.*/ColorScheme=$1/" "$file" > "$tmp"
    else
        cp "$file" "$tmp"
        printf 'ColorScheme=%s\n' "$1" >> "$tmp"
    fi
    mv "$tmp" "$file"
fi
exit 0
STUB
chmod +x "$ROOT/bin/plasma-apply-colorscheme" || exit 1

GLOBALS="$XDG_CONFIG_HOME/kdeglobals"
STATE="$XDG_CONFIG_HOME/dmt-material-colorsrc"

fail() {
    echo "accent-transitions: FAIL: $1" >&2
    exit 1
}

expect() { # actual expected message
    if [ "$1" != "$2" ]; then
        fail "$3: expected [$2], got [$1]"
    fi
}

value() { # file key -> value or empty
    sed -n "s/^$2=//p" "$1" 2>/dev/null | head -n 1
}

has_key() { # file key
    [ -f "$1" ] && grep -q "^$2=" "$1"
}

scheme() { value "$GLOBALS" ColorScheme; }
accent() { value "$GLOBALS" AccentColor; }
wallpaper_flag() { value "$GLOBALS" accentColorFromWallpaper; }
recorded() { has_key "$STATE" Recorded && [ "$(value "$STATE" Recorded)" = true ] && echo true || echo false; }
saved_accent() { value "$STATE" AccentColor; }
saved_wallpaper() { value "$STATE" accentColorFromWallpaper; }

reset() {
    rm -f "$GLOBALS" "$STATE" "$DMT_STUB_LOG" \
        "$XDG_RUNTIME_DIR/dmt-material-update.lock" \
        "$XDG_RUNTIME_DIR/dmt-material-watch.lock"
}

seed_globals() { # scheme accent(-=absent) wallpaper(-=absent)
    reset
    {
        printf '[General]\nColorScheme=%s\n' "$1"
        [ "$2" != - ] && printf 'AccentColor=%s\n' "$2"
        [ "$3" != - ] && printf 'accentColorFromWallpaper=%s\n' "$3"
    } > "$GLOBALS"
}

seed_record() { # accent(-=absent) wallpaper(-=absent)
    {
        printf '[AccentBeforeMaterial]\n'
        [ "$1" != - ] && printf 'AccentColor=%s\n' "$1"
        [ "$2" != - ] && printf 'accentColorFromWallpaper=%s\n' "$2"
        printf 'Recorded=true\n'
    } > "$STATE"
}

select_mode() {
    "$BIN" --select "$1" || fail "--select $1 failed"
    [ "$1" = material ] && kill_watchers
}

run_watch() {
    if command -v timeout >/dev/null 2>&1; then
        timeout 15 "$BIN" --watch || fail "--watch failed"
    else
        "$BIN" --watch || fail "--watch failed"
    fi
}

ORIGINAL="10,20,30,255"
TEMPORARY="0,0,0,0"

# Pastel -> Fixed restores the original preference.
seed_globals DMTDark "$ORIGINAL" false
select_mode pastel
expect "$(scheme)" DMTDarkPastel "pastel scheme"
expect "$(wallpaper_flag)" true "pastel wallpaper flag"
expect "$(accent)" "$ORIGINAL" "pastel keeps accent"
expect "$(recorded)" true "pastel records baseline"
expect "$(saved_accent)" "$ORIGINAL" "pastel saved accent"
expect "$(saved_wallpaper)" false "pastel saved wallpaper flag"
select_mode fixed
expect "$(scheme)" DMTDark "fixed scheme"
expect "$(wallpaper_flag)" false "fixed restores wallpaper flag"
expect "$(accent)" "$ORIGINAL" "fixed restores accent"
expect "$(recorded)" false "fixed retires baseline"

# Pastel -> Material -> Fixed keeps the Pastel baseline, not the Pastel values.
seed_globals DMTDark "$ORIGINAL" false
select_mode pastel
select_mode material
expect "$(scheme)" DMTDarkMaterial "material scheme"
expect "$(accent)" "$TEMPORARY" "material temporary accent"
expect "$(wallpaper_flag)" false "material temporary wallpaper flag"
expect "$(recorded)" true "material keeps baseline"
expect "$(saved_accent)" "$ORIGINAL" "material retains original accent"
expect "$(saved_wallpaper)" false "material retains original wallpaper flag"
select_mode fixed
expect "$(wallpaper_flag)" false "fixed after material restores flag"
expect "$(accent)" "$ORIGINAL" "fixed after material restores accent"
expect "$(recorded)" false "fixed after material retires baseline"

# Material -> Pastel -> Fixed reuses the record and restores a missing key.
seed_globals DMTDark "$ORIGINAL" -
select_mode material
expect "$(recorded)" true "material records baseline"
expect "$(saved_accent)" "$ORIGINAL" "material saved accent"
if has_key "$STATE" accentColorFromWallpaper; then
    fail "material invented a wallpaper key that was absent"
fi
select_mode pastel
expect "$(scheme)" DMTDarkPastel "pastel after material scheme"
expect "$(accent)" "$ORIGINAL" "pastel after material restores accent"
expect "$(wallpaper_flag)" true "pastel after material flag"
expect "$(recorded)" true "pastel after material keeps baseline"
expect "$(saved_accent)" "$ORIGINAL" "pastel after material retains saved accent"
if has_key "$STATE" accentColorFromWallpaper; then
    fail "pastel invented a saved wallpaper key"
fi
select_mode fixed
expect "$(accent)" "$ORIGINAL" "fixed after pastel restores accent"
if has_key "$GLOBALS" accentColorFromWallpaper; then
    fail "fixed after pastel restored a wallpaper key that was absent"
fi
expect "$(recorded)" false "fixed after pastel retires baseline"

# Missing keys on first Pastel entry are recorded as absent, not invented.
seed_globals DMTDark - -
select_mode pastel
expect "$(recorded)" true "pastel records missing-key baseline"
if has_key "$STATE" AccentColor || has_key "$STATE" accentColorFromWallpaper; then
    fail "pastel invented saved accent keys"
fi
select_mode fixed
if has_key "$GLOBALS" AccentColor || has_key "$GLOBALS" accentColorFromWallpaper; then
    fail "fixed invented accent keys"
fi
expect "$(recorded)" false "fixed retires missing-key baseline"

# An old Pastel profile with no record must not invent a baseline on Material.
seed_globals DMTDarkPastel "$ORIGINAL" true
select_mode material
expect "$(scheme)" DMTDarkMaterial "old pastel -> material scheme"
expect "$(recorded)" false "old pastel -> material invents no record"
select_mode fixed
expect "$(scheme)" DMTDark "old pastel -> fixed scheme"
expect "$(recorded)" false "old pastel -> fixed invents no record"

# A failed apply rolls globals back and keeps the record for a retry.
seed_globals DMTDark "$ORIGINAL" false
DMT_STUB_FAIL=1 "$BIN" --select pastel || true
expect "$(scheme)" DMTDark "failed apply keeps scheme"
expect "$(wallpaper_flag)" false "failed apply rolls back wallpaper flag"
expect "$(accent)" "$ORIGINAL" "failed apply rolls back accent"
expect "$(recorded)" true "failed apply keeps baseline"
select_mode pastel
expect "$(scheme)" DMTDarkPastel "retry applies pastel"

# Watcher startup on intentional Pastel keeps the common baseline.
seed_globals DMTDarkPastel "$ORIGINAL" true
seed_record "$ORIGINAL" false
run_watch
expect "$(recorded)" true "watcher keeps pastel baseline"
expect "$(accent)" "$ORIGINAL" "watcher keeps pastel accent"
expect "$(wallpaper_flag)" true "watcher keeps pastel flag"

# Watcher startup still recovers a genuine interrupted Material transition.
seed_globals DMTDark "$TEMPORARY" false
seed_record "$ORIGINAL" true
run_watch
expect "$(accent)" "$ORIGINAL" "watcher recovers interrupted accent"
expect "$(wallpaper_flag)" true "watcher recovers interrupted flag"
expect "$(recorded)" false "watcher retires recovered baseline"
grep -q -- '--accent-color #ff0a141e' "$DMT_STUB_LOG" || fail "watcher did not apply recovered accent"

echo "accent-transitions: all scenarios passed"
