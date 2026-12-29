#!/bin/sh
# Regression fixture for #76: the pre-dynamic accent baseline must be kept
# across Pastel <-> Material 3 and restored exactly on return to Fixed.
# Runs the real --select/--watch entry points with isolated XDG dirs and a
# stub plasma-apply-colorscheme that applies the requested ColorScheme.
set -u

BIN=${1:?usage: test-accent-transitions.sh <dmt-material-colors> <DMTDark.colors>}
TEMPLATE=${2:?usage: test-accent-transitions.sh <dmt-material-colors> <DMTDark.colors>}

ROOT=$(mktemp -d "${TMPDIR:-/tmp}/dmt-accent-transitions.XXXXXX") || exit 1
watcher_lock="$ROOT/runtime/dmt-material-watch.lock"

read_watcher_pid() {
    [ -s "$watcher_lock" ] && IFS= read -r watcher_pid < "$watcher_lock" || return 1
    case "$watcher_pid" in
        ''|*[!0-9]*) return 1 ;;
    esac
}

watcher_running() {
    process="/proc/$watcher_pid"
    # A terminated process can keep its PID under a container that does
    # not reap orphans, but its environment is already gone.
    [ -r "$process/environ" ] &&
        tr '\000' '\n' 2>/dev/null < "$process/environ" | grep -Fxq "XDG_RUNTIME_DIR=$ROOT/runtime"
}

stop_watcher() {
    if read_watcher_pid && watcher_running; then
        kill "$watcher_pid" 2>/dev/null || true
        attempt=0
        while watcher_running; do
            if [ "$attempt" -eq 100 ]; then
                kill -KILL "$watcher_pid" 2>/dev/null || true
            fi
            [ "$attempt" -lt 120 ] || return 1
            sleep 0.05
            attempt=$((attempt + 1))
        done
    fi
    rm -f "$watcher_lock"
}

wait_for_watcher() {
    attempt=0
    until read_watcher_pid && watcher_running; do
        [ "$attempt" -lt 100 ] || fail "watcher did not start"
        sleep 0.05
        attempt=$((attempt + 1))
    done
}

cleanup() {
    stop_watcher
    rm -rf "$ROOT"
}
trap cleanup EXIT
trap 'exit 1' INT TERM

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
kill_parent="${DMT_STUB_KILL_PARENT:-0}"
if [ "$kill_parent" != 0 ]; then
    case "${1:-}:$(tr '\000' ' ' < "/proc/$PPID/cmdline")" in
        DMTDark:*dmt-material-colors*--select*fixed*|DMTDarkMaterial:*dmt-material-colors*--select*material*|DMTDarkPastel:*dmt-material-colors*--select*pastel*) ;;
        *) exit 1 ;;
    esac
    if [ "$kill_parent" = 1 ]; then
        kill -9 "$PPID"
        exit 1
    fi
fi
if [ "${DMT_STUB_FAIL:-0}" = 1 ]; then
    exit 1
fi
case "${1:-}" in
    --*)
        if [ -n "${DMT_STUB_ACCENT_VARIANT:-}" ]; then
            sed -i "s/^ColorScheme=.*/ColorScheme=$DMT_STUB_ACCENT_VARIANT/" "$XDG_CONFIG_HOME/kdeglobals"
        elif [ "${DMT_STUB_SUPERSEDE_REAPPLY:-0}" = 1 ]; then
            case "$2" in
                '#ff5384b4')
                    sed -i 's/^AccentColor=.*/AccentColor=60,70,80/; s/^accentColorFromWallpaper=.*/accentColorFromWallpaper=false/' "$XDG_CONFIG_HOME/kdeglobals"
                    ;;
                '#ff3c4650')
                    sed -i 's/^ColorScheme=.*/ColorScheme=DMTLightPastel/' "$XDG_CONFIG_HOME/kdeglobals"
                    ;;
            esac
        fi
        exit 0
        ;;
esac
file="$XDG_CONFIG_HOME/kdeglobals"
failure_stage="${DMT_STUB_TRANSITION_FAILURE:-}"
case "$failure_stage" in
    before-manual|after-manual)
        sed -i 's/^AccentColor=.*/AccentColor=50,60,70/; s/^accentColorFromWallpaper=.*/accentColorFromWallpaper=false/' "$file"
        ;;
esac
[ "$failure_stage" != before-manual ] || exit 1
if [ -f "$file" ]; then
    tmp="$XDG_CONFIG_HOME/.kdeglobals.tmp"
    applied_scheme="${DMT_STUB_TRANSITION_VARIANT:-$1}"
    if grep -q '^ColorScheme=' "$file"; then
        sed "s/^ColorScheme=.*/ColorScheme=$applied_scheme/" "$file" > "$tmp"
    else
        cp "$file" "$tmp"
        printf 'ColorScheme=%s\n' "$applied_scheme" >> "$tmp"
    fi
    mv "$tmp" "$file"
fi
if [ "$kill_parent" = 2 ]; then
    kill -9 "$PPID"
    exit 1
fi
[ -z "$failure_stage" ]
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
pending() { has_key "$STATE" PendingPaletteTransition && [ "$(value "$STATE" PendingPaletteTransition)" = true ] && echo true || echo false; }

reset() {
    stop_watcher || fail "watcher did not stop"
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

seed_pending() { # accent(-=absent) wallpaper(-=absent); appends after seed_record
    {
        printf '[AccentBeforePaletteTransition]\n'
        [ "$1" != - ] && printf 'AccentColor=%s\n' "$1"
        [ "$2" != - ] && printf 'accentColorFromWallpaper=%s\n' "$2"
        printf 'PendingPaletteTransition=true\n'
    } >> "$STATE"
}

select_mode() {
    "$BIN" --select "$1" || fail "--select $1 failed"
    if [ "$1" = material ] || [ "$1" = pastel ]; then
        # The detached child creates this private lock after initialization.
        wait_for_watcher
        stop_watcher || fail "invalid watcher lock"
    fi
}

# Like select_mode pastel, but leave the private watcher running so the
# caller can exercise external scheme changes against it.
select_pastel_keep_watcher() {
    "$BIN" --select pastel || fail "--select pastel failed"
    wait_for_watcher
}

# Start a private --watch in the background; the caller must stop_watcher.
start_watch() {
    "$BIN" --watch &
    wait_for_watcher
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
grep -q -- '--accent-color #ff0a141e' "$DMT_STUB_LOG" || fail "Pastel did not apply the restored accent"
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

# An old Pastel profile has no historical baseline. Before taking over,
# Material saves the observable Pastel values, as it did before this change.
seed_globals DMTDarkPastel "$ORIGINAL" true
select_mode material
expect "$(scheme)" DMTDarkMaterial "old pastel -> material scheme"
expect "$(saved_accent)" "$ORIGINAL" "old pastel keeps the observable accent"
expect "$(saved_wallpaper)" true "old pastel keeps the observable wallpaper flag"
select_mode fixed
expect "$(scheme)" DMTDark "old pastel -> fixed scheme"
expect "$(wallpaper_flag)" true "old pastel -> fixed restores the observable wallpaper flag"
expect "$(accent)" "$ORIGINAL" "old pastel -> fixed restores the observable accent"
expect "$(recorded)" false "old pastel -> fixed retires fallback"

# A failed legacy transition did not establish a baseline. A later manual
# selection must survive either a Material retry or a direct return to Fixed.
for next in fixed material; do
    seed_globals DMTDarkPastel "$ORIGINAL" true
    if DMT_STUB_FAIL=1 "$BIN" --select material; then
        fail "failed legacy transition reported success"
    fi
    expect "$(scheme)" DMTDarkPastel "failed legacy transition keeps Pastel"
    expect "$(recorded)" false "failed legacy transition has no provisional baseline"
    sed -i "s/^AccentColor=.*/AccentColor=50,60,70/; s/^accentColorFromWallpaper=.*/accentColorFromWallpaper=false/" "$GLOBALS"
    if [ "$next" = material ]; then
        select_mode material
    fi
    select_mode fixed
    expect "$(accent)" 50,60,70 "manual accent after failed legacy transition"
    expect "$(wallpaper_flag)" false "manual mode after failed legacy transition"
done

# A failed apply rolls globals back and keeps the record for a retry.
seed_globals DMTDark "$ORIGINAL" false
DMT_STUB_FAIL=1 "$BIN" --select pastel || true
expect "$(scheme)" DMTDark "failed apply keeps scheme"
expect "$(wallpaper_flag)" false "failed apply rolls back wallpaper flag"
expect "$(accent)" "$ORIGINAL" "failed apply rolls back accent"
expect "$(recorded)" false "failed entry retires the provisional baseline"
select_mode pastel
expect "$(scheme)" DMTDarkPastel "retry applies pastel"

# Watcher startup on intentional Pastel keeps the common baseline.
seed_globals DMTDarkPastel "$ORIGINAL" true
seed_record "$ORIGINAL" false
start_watch
expect "$(recorded)" true "watcher keeps pastel baseline"
expect "$(accent)" "$ORIGINAL" "watcher keeps pastel accent"
expect "$(wallpaper_flag)" true "watcher keeps pastel flag"
stop_watcher

# An interrupted Pastel -> Material transition still belongs to Pastel.
seed_globals DMTDarkPastel "$TEMPORARY" false
seed_record "$ORIGINAL" false
printf 'MaterialOwnsAccent=true\n' >> "$STATE"
start_watch
expect "$(scheme)" DMTDarkPastel "watcher keeps interrupted pastel scheme"
expect "$(wallpaper_flag)" true "watcher restores pastel wallpaper flag"
expect "$(accent)" "$ORIGINAL" "watcher restores pastel accent"
expect "$(recorded)" true "watcher retains the baseline until Fixed"
stop_watcher
select_mode fixed
expect "$(wallpaper_flag)" false "fixed restores original flag after interrupted transition"
expect "$(recorded)" false "fixed retires recovered pastel baseline"

# An interrupted legacy transition restored to Pastel has no pre-Pastel
# baseline. The temporary backup is retired as soon as recovery completes.
seed_globals DMTDarkPastel "$TEMPORARY" false
seed_record "$ORIGINAL" true
printf 'MaterialOwnsAccent=true\nLegacyPastelFallback=true\n' >> "$STATE"
run_watch
expect "$(accent)" "$ORIGINAL" "watcher restores observable legacy accent"
expect "$(wallpaper_flag)" true "watcher restores legacy Pastel mode"
expect "$(recorded)" false "watcher retires recovered legacy fallback"
sed -i "s/^AccentColor=.*/AccentColor=50,60,70/; s/^accentColorFromWallpaper=.*/accentColorFromWallpaper=false/" "$GLOBALS"
select_mode fixed
expect "$(accent)" 50,60,70 "manual accent after interrupted legacy transition"

# Leaving Pastel outside DMT must not confuse Plasma's default accent with a
# temporary Material accent.
seed_globals DMTDark "$ORIGINAL" false
select_mode pastel
sed -i "s/^ColorScheme=.*/ColorScheme=BreezeDark/; s/^AccentColor=.*/AccentColor=$TEMPORARY/; s/^accentColorFromWallpaper=.*/accentColorFromWallpaper=false/" "$GLOBALS"
run_watch
expect "$(scheme)" BreezeDark "watcher keeps external scheme"
expect "$(accent)" "$TEMPORARY" "watcher keeps selected default accent"
expect "$(wallpaper_flag)" false "watcher keeps selected default flag"
expect "$(recorded)" false "watcher retires abandoned Pastel baseline"

# Watcher startup still recovers a genuine interrupted Material transition.
seed_globals DMTDark "$TEMPORARY" false
seed_record "$ORIGINAL" true
run_watch
expect "$(accent)" "$ORIGINAL" "watcher recovers interrupted accent"
expect "$(wallpaper_flag)" true "watcher recovers interrupted flag"
expect "$(recorded)" false "watcher retires recovered baseline"
grep -q -- '--accent-color #ff0a141e' "$DMT_STUB_LOG" || fail "watcher did not apply recovered accent"

# A --select fixed killed inside plasma-apply-colorscheme leaves Pastel with
# the restored Fixed values; the watcher must restore the pre-exit Pastel
# state and keep the established baseline.
seed_globals DMTDark "$ORIGINAL" false
select_mode pastel
DMT_STUB_KILL_PARENT=1 "$BIN" --select fixed || true
expect "$(scheme)" DMTDarkPastel "killed fixed exit keeps Pastel scheme"
expect "$(accent)" "$ORIGINAL" "killed fixed exit keeps Pastel accent"
expect "$(wallpaper_flag)" true "killed fixed exit keeps Pastel flag"
expect "$(pending)" true "killed fixed exit keeps pending snapshot"
expect "$(recorded)" true "killed fixed exit keeps baseline"
start_watch
expect "$(scheme)" DMTDarkPastel "watcher keeps Pastel after killed exit"
expect "$(accent)" "$ORIGINAL" "watcher restores Pastel accent after killed exit"
expect "$(wallpaper_flag)" true "watcher restores Pastel flag after killed exit"
expect "$(pending)" false "watcher clears pending snapshot"
expect "$(recorded)" true "watcher keeps baseline after killed exit"
stop_watcher
select_mode fixed
expect "$(wallpaper_flag)" false "fixed after recovery restores flag"
expect "$(recorded)" false "fixed after recovery retires baseline"
expect "$(pending)" false "fixed after recovery keeps pending cleared"

# A newer explicit edit after the interruption is respected, not overwritten.
seed_globals DMTDarkPastel "$ORIGINAL" false
seed_record "$ORIGINAL" false
seed_pending "$ORIGINAL" true
sed -i "s/^AccentColor=.*/AccentColor=50,60,70/" "$GLOBALS"
start_watch
expect "$(accent)" 50,60,70 "watcher respects newer accent edit"
expect "$(wallpaper_flag)" false "watcher respects newer flag edit"
expect "$(pending)" false "watcher clears pending after newer edit"
expect "$(recorded)" true "watcher keeps baseline after newer edit"
stop_watcher

# A stale snapshot for an already-applied Fixed transition is skipped.
seed_globals DMTDark "$ORIGINAL" false
seed_record "$ORIGINAL" false
seed_pending "$ORIGINAL" true
run_watch
expect "$(scheme)" DMTDark "watcher keeps applied Fixed scheme"
expect "$(accent)" "$ORIGINAL" "watcher keeps applied Fixed accent"
expect "$(wallpaper_flag)" false "watcher keeps applied Fixed flag"
expect "$(pending)" false "watcher clears stale pending snapshot"
expect "$(recorded)" false "watcher retires baseline for applied Fixed"

# An interrupted exit toward Material restores the observed Pastel values,
# leaving the original pre-Pastel accent available for Fixed.
for flag in true false; do
    seed_globals DMTDark "$ORIGINAL" false
    select_mode pastel
    sed -i "s/^AccentColor=.*/AccentColor=50,60,70/; s/^accentColorFromWallpaper=.*/accentColorFromWallpaper=$flag/" "$GLOBALS"
    if DMT_STUB_KILL_PARENT=1 "$BIN" --select material; then
        fail "interrupted Material exit reported success"
    fi
    expect "$(scheme)" DMTDarkPastel "killed material exit keeps Pastel"
    expect "$(pending)" true "killed material exit keeps snapshot"
    start_watch
    expect "$(accent)" 50,60,70 "watcher restores observed Pastel accent"
    expect "$(wallpaper_flag)" "$flag" "watcher restores observed Pastel mode"
    expect "$(pending)" false "watcher retires Material exit snapshot"
    stop_watcher
    select_mode fixed
    expect "$(accent)" "$ORIGINAL" "Fixed restores the original baseline after recovery"
    expect "$(wallpaper_flag)" false "Fixed restores the original mode after recovery"
done

# A first Pastel entry killed before changing scheme must not turn a
# provisional baseline into the source for a later successful transition.
for recovery in watch retry; do
    seed_globals DMTDark "$ORIGINAL" false
    if DMT_STUB_KILL_PARENT=1 "$BIN" --select pastel; then
        fail "interrupted Pastel entry reported success"
    fi
    expect "$(scheme)" DMTDark "interrupted entry keeps Fixed scheme"
    expect "$(pending)" true "interrupted entry keeps snapshot"
    if [ "$recovery" = watch ]; then
        run_watch
        expect "$(wallpaper_flag)" false "watcher rolls back interrupted entry"
        expect "$(recorded)" false "watcher retires provisional record"
    fi
    select_mode pastel
    select_mode fixed
    expect "$(accent)" "$ORIGINAL" "Fixed restores accent after entry retry"
    expect "$(wallpaper_flag)" false "Fixed restores original mode after entry retry"
done

# An externally selected Pastel after a failed first DMT entry has no DMT
# baseline. Choosing Fixed later must leave the external accent alone.
for mode in pastel material; do
    seed_globals DMTDark "$ORIGINAL" false
    if DMT_STUB_FAIL=1 "$BIN" --select "$mode"; then
        fail "failed first $mode entry reported success"
    fi
    expect "$(recorded)" false "failed first $mode entry leaves no baseline"
    sed -i 's/^ColorScheme=.*/ColorScheme=DMTDarkPastel/; s/^AccentColor=.*/AccentColor=50,60,70/' "$GLOBALS"
    select_mode fixed
    expect "$(accent)" 50,60,70 "Fixed keeps external accent after failed first $mode entry"
done

# An unrelated scheme chosen after an interruption abandons the provisional
# baseline, so a later external Pastel selection cannot inherit that record.
seed_globals DMTDark "$ORIGINAL" false
if DMT_STUB_KILL_PARENT=1 "$BIN" --select pastel; then
    fail "interrupted entry reported success"
fi
sed -i 's/^ColorScheme=.*/ColorScheme=BreezeDark/' "$GLOBALS"
run_watch
expect "$(recorded)" false "unrelated scheme retires provisional record"
sed -i 's/^ColorScheme=.*/ColorScheme=DMTDarkPastel/; s/^AccentColor=.*/AccentColor=50,60,70/' "$GLOBALS"
select_mode fixed
expect "$(accent)" 50,60,70 "external Pastel keeps its own accent"

# First Material entry is provisional too: a later external Pastel scheme
# must not inherit its baseline if the initial helper never applied Material.
seed_globals DMTDark "$ORIGINAL" false
if DMT_STUB_KILL_PARENT=1 "$BIN" --select material; then
    fail "interrupted first Material entry reported success"
fi
expect "$(pending)" true "interrupted first Material entry keeps snapshot"
sed -i 's/^ColorScheme=.*/ColorScheme=DMTDarkPastel/; s/^AccentColor=.*/AccentColor=50,60,70/' "$GLOBALS"
select_mode fixed
expect "$(accent)" 50,60,70 "external Pastel keeps its own accent after interrupted Material"

# External leave from DMT-managed Pastel retires the baseline, so a later
# external re-entry to Pastel cannot inherit it on return to Fixed.
ABANDONED="83,132,180"
MANUAL="194,132,103"
seed_globals DMTDark "$ABANDONED" false
run_watch
select_pastel_keep_watcher
expect "$(scheme)" DMTDarkPastel "external-leave scenario enters Pastel"
expect "$(recorded)" true "external-leave scenario records baseline"
sed -i 's/^ColorScheme=.*/ColorScheme=BreezeDark/' "$GLOBALS"
attempt=0
while [ "$(recorded)" = true ]; do
    [ "$attempt" -lt 80 ] || fail "watcher did not retire baseline after external leave"
    sleep 0.2
    attempt=$((attempt + 1))
done
stop_watcher
sed -i "s/^AccentColor=.*/AccentColor=$MANUAL/; s/^accentColorFromWallpaper=.*/accentColorFromWallpaper=false/" "$GLOBALS"
sed -i 's/^ColorScheme=.*/ColorScheme=DMTDarkPastel/' "$GLOBALS"
select_mode fixed
expect "$(scheme)" DMTDark "external re-entry returns to Fixed"
expect "$(accent)" "$MANUAL" "Fixed keeps manual accent after external re-entry"
expect "$(wallpaper_flag)" false "Fixed keeps manual flag after external re-entry"
expect "$(recorded)" false "external re-entry has no baseline to restore"

# Observing active Material confirms ownership even if the selector was
# interrupted or Plasma activated the other Material flavor.
for interruption in applied alternate; do
    seed_globals DMTDark "$ORIGINAL" false
    if [ "$interruption" = applied ]; then
        kill_stage=2
    else
        kill_stage=1
    fi
    if DMT_STUB_KILL_PARENT="$kill_stage" "$BIN" --select material; then
        fail "interrupted Material entry reported success"
    fi
    if [ "$interruption" = alternate ]; then
        sed -i 's/^ColorScheme=.*/ColorScheme=DMTLightMaterial/' "$GLOBALS"
    fi
    expect "$(pending)" true "Material entry still has a pending snapshot"
    "$BIN" --watch &
    material_watcher=$!
    attempt=0
    while [ "$(pending)" = true ]; do
        [ "$attempt" -lt 100 ] || fail "active Material snapshot was not finalized"
        sleep 0.05
        attempt=$((attempt + 1))
    done
    expect "$(recorded)" true "active Material keeps the original accent"
    sed -i 's/^ColorScheme=.*/ColorScheme=BreezeDark/' "$GLOBALS"
    wait "$material_watcher" || fail "Material watcher failed after external scheme switch"
    expect "$(accent)" "$ORIGINAL" "watcher recovers original accent after active Material"
    expect "$(recorded)" false "watcher retires the Material record after external exit"
done

# If an interrupted first Material attempt still owns the temporary accent
# after an external scheme change, the original #75 recovery still applies.
for external in BreezeDark DMTDarkPastel; do
    seed_globals DMTDark "$ORIGINAL" true
    if DMT_STUB_KILL_PARENT=1 "$BIN" --select material; then
        fail "interrupted first Material entry reported success"
    fi
    expect "$(pending)" true "interrupted Material write retains snapshot"
    sed -i "s/^ColorScheme=.*/ColorScheme=$external/" "$GLOBALS"
    DMT_STUB_FAIL=1 run_watch
    expect "$(pending)" true "failed recovery preserves interrupted attempt snapshot"
    run_watch
    expect "$(accent)" "$ORIGINAL" "watcher recovers Material accent after external exit"
    expect "$(wallpaper_flag)" true "watcher recovers Material flag after external exit"
    expect "$(pending)" false "watcher retires interrupted attempt snapshot"
    expect "$(recorded)" false "watcher retires recovered accent"
done

# An abandoned Material attempt from Pastel must recover the observed
# pre-attempt accent, even when Plasma has already chosen an external scheme.
seed_globals DMTDark "$ORIGINAL" false
select_mode pastel
sed -i 's/^AccentColor=.*/AccentColor=50,60,70/; s/^accentColorFromWallpaper=.*/accentColorFromWallpaper=false/' "$GLOBALS"
if DMT_STUB_KILL_PARENT=1 "$BIN" --select material; then
    fail "interrupted Pastel-to-Material exit reported success"
fi
sed -i 's/^ColorScheme=.*/ColorScheme=BreezeDark/' "$GLOBALS"
run_watch
expect "$(accent)" 50,60,70 "external exit recovers observed Pastel accent"
expect "$(wallpaper_flag)" false "external exit recovers observed Pastel flag"
expect "$(pending)" false "external exit retires interrupted attempt snapshot"
expect "$(recorded)" false "external exit retires the pre-dynamic baseline"

# Before Plasma applies Fixed, an external scheme keeps the observed
# Pastel keys unless the user has selected a newer accent.
for newest in no yes; do
    seed_globals DMTDark "$ORIGINAL" false
    select_mode pastel
    sed -i 's/^AccentColor=.*/AccentColor=29,53,79/' "$GLOBALS"
    if DMT_STUB_KILL_PARENT=1 "$BIN" --select fixed; then
        fail "interrupted Fixed transition reported success"
    fi
    sed -i 's/^ColorScheme=.*/ColorScheme=BreezeDark/' "$GLOBALS"
    if [ "$newest" = yes ]; then
        sed -i 's/^AccentColor=.*/AccentColor=50,60,70/; s/^accentColorFromWallpaper=.*/accentColorFromWallpaper=false/' "$GLOBALS"
    fi
    run_watch
    if [ "$newest" = yes ]; then
        expect "$(accent)" 50,60,70 "external scheme keeps newer accent"
        expect "$(wallpaper_flag)" false "external scheme keeps newer mode"
    else
        expect "$(accent)" 29,53,79 "external scheme retains observed Pastel accent"
        expect "$(wallpaper_flag)" true "external scheme retains observed Pastel flag"
    fi
    expect "$(pending)" false "external scheme retires interrupted Fixed snapshot"
    expect "$(recorded)" false "external scheme retires pre-dynamic baseline"
done

# If Plasma applied Fixed before interruption, finish restoring the original
# accent only while Fixed is still current. A later external scheme wins.
for successor in fixed external external-after-restore; do
    seed_globals DMTDark "$ORIGINAL" false
    select_mode pastel
    sed -i 's/^AccentColor=.*/AccentColor=29,53,79/' "$GLOBALS"
    if DMT_STUB_KILL_PARENT=2 "$BIN" --select fixed; then
        fail "interrupted applied Fixed exit reported success"
    fi
    expect "$(scheme)" DMTDark "helper applied Fixed before interruption"
    expect "$(pending)" true "applied Fixed exit keeps pending snapshot"
    if [ "$successor" != fixed ]; then
        sed -i 's/^ColorScheme=.*/ColorScheme=BreezeDark/' "$GLOBALS"
    fi
    if [ "$successor" = external-after-restore ]; then
        # The selector may also stop after saving the baseline and before clearing its snapshot.
        sed -i "s/^AccentColor=.*/AccentColor=$ORIGINAL/; s/^accentColorFromWallpaper=.*/accentColorFromWallpaper=false/" "$GLOBALS"
    fi
    run_watch
    if [ "$successor" = external ]; then
        expect "$(accent)" 29,53,79 "external scheme keeps the accent observed before recovery"
        expect "$(wallpaper_flag)" true "external scheme keeps its wallpaper accent preference"
    else
        expect "$(accent)" "$ORIGINAL" "watcher finishes or preserves restored Fixed accent"
        expect "$(wallpaper_flag)" false "watcher preserves restored Fixed accent preference"
    fi
    expect "$(pending)" false "watcher retires confirmed Fixed snapshot"
    expect "$(recorded)" false "watcher retires completed Pastel baseline"
done

# A failed report from the helper does not undo a concurrent user accent.
# When the scheme was already applied, the selector can still finish.
for stage in before-manual after after-manual; do
    seed_globals DMTDark "$ORIGINAL" false
    select_mode pastel
    sed -i 's/^AccentColor=.*/AccentColor=29,53,79/' "$GLOBALS"
    if [ "$stage" = before-manual ]; then
        if DMT_STUB_TRANSITION_FAILURE="$stage" "$BIN" --select fixed; then
            fail "unapplied Fixed transition reported success"
        fi
        expect "$(scheme)" DMTDarkPastel "failed Fixed transition keeps Pastel"
        expect "$(accent)" 50,60,70 "failed Fixed transition keeps newer accent"
        expect "$(wallpaper_flag)" false "failed Fixed transition keeps newer accent preference"
        expect "$(recorded)" true "failed Fixed transition keeps pre-dynamic baseline"
        select_mode fixed
    else
        DMT_STUB_TRANSITION_FAILURE="$stage" "$BIN" --select fixed || fail "applied Fixed transition failed to finish"
    fi
    if [ "$stage" = after-manual ]; then
        expect "$(accent)" 50,60,70 "applied Fixed keeps newer accent"
    else
        expect "$(accent)" "$ORIGINAL" "Fixed restores baseline after failure or retry"
    fi
    expect "$(scheme)" DMTDark "Fixed is active"
    expect "$(wallpaper_flag)" false "Fixed preserves restored or newer preference"
    expect "$(pending)" false "completed Fixed retires pending snapshot"
    expect "$(recorded)" false "completed Fixed retires baseline"
done

# Both dynamic schemes can also apply before the helper fails. The
# pre-dynamic baseline survives first entry and transitions between them.
for entry in fixed pastel material; do
    for target in pastel material; do
        [ "$entry" != "$target" ] || continue
        seed_globals DMTDark "$ORIGINAL" false
        if [ "$entry" != fixed ]; then
            select_mode "$entry"
        fi
        DMT_STUB_TRANSITION_FAILURE=after select_mode "$target"
        expect "$(recorded)" true "applied dynamic scheme keeps pre-dynamic baseline"
        expect "$(pending)" false "applied dynamic scheme clears transition snapshot"
        select_mode fixed
        expect "$(accent)" "$ORIGINAL" "Fixed restores baseline after dynamic timeout"
        expect "$(wallpaper_flag)" false "Fixed restores preference after dynamic timeout"
    done
done

# A light/dark switch after Plasma applies the mode keeps its ownership
# and baseline even if the original command then fails.
for variant in DMTLightPastel DMTLightMaterial; do
    case "$variant" in
        *Pastel) target=pastel ;;
        *Material) target=material ;;
    esac
    seed_globals DMTDark "$ORIGINAL" false
    DMT_STUB_TRANSITION_FAILURE=after DMT_STUB_TRANSITION_VARIANT="$variant" select_mode "$target"
    expect "$(scheme)" "$variant" "timeout preserves applied dynamic variant"
    expect "$(recorded)" true "alternate variant keeps baseline"
    if [ "$target" = material ]; then
        expect "$(accent)" "$TEMPORARY" "alternate Material keeps temporary accent"
        expect "$(wallpaper_flag)" false "alternate Material keeps wallpaper accent disabled"
    else
        expect "$(wallpaper_flag)" true "alternate Pastel keeps wallpaper accent enabled"
    fi
    select_mode fixed
    expect "$(scheme)" DMTLight "Fixed uses base of current variant"
    expect "$(accent)" "$ORIGINAL" "Fixed restores baseline from alternate variant"
    expect "$(wallpaper_flag)" false "Fixed restores preference from alternate variant"
done

# The watcher recognizes the same mode if the selector was interrupted
# after Plasma applied the alternate variant during a first Pastel entry.
seed_globals DMTDark "$ORIGINAL" false
if DMT_STUB_KILL_PARENT=2 DMT_STUB_TRANSITION_VARIANT=DMTLightPastel "$BIN" --select pastel; then
    fail "interrupted alternate Pastel entry reported success"
fi
expect "$(scheme)" DMTLightPastel "helper applied alternate Pastel before interruption"
expect "$(pending)" true "interrupted alternate Pastel keeps pending snapshot"
start_watch
expect "$(pending)" false "watcher clears confirmed alternate Pastel snapshot"
expect "$(recorded)" true "watcher preserves alternate Pastel baseline"
stop_watcher
sed -i 's/^AccentColor=.*/AccentColor=29,53,79/' "$GLOBALS"
select_mode fixed
expect "$(scheme)" DMTLight "Fixed uses base of recovered Pastel variant"
expect "$(accent)" "$ORIGINAL" "Fixed restores baseline from recovered Pastel variant"
expect "$(wallpaper_flag)" false "Fixed restores preference from recovered Pastel variant"

# Managed Material -> Pastel killed before the scheme applies must leave
# Material's temporary keys intact and keep a pending snapshot.
seed_globals DMTDark "83,132,180" true
select_mode material
if DMT_STUB_KILL_PARENT=1 "$BIN" --select pastel; then
    fail "interrupted Material -> Pastel reported success"
fi
expect "$(scheme)" DMTDarkMaterial "killed Pastel entry keeps Material"
expect "$(accent)" "$TEMPORARY" "killed Pastel entry keeps Material accent"
expect "$(wallpaper_flag)" false "killed Pastel entry keeps Material flag"
expect "$(pending)" true "killed Pastel entry keeps snapshot"
expect "$(recorded)" true "killed Pastel entry keeps baseline"
start_watch
expect "$(accent)" "$TEMPORARY" "watcher keeps Material accent after killed entry"
expect "$(wallpaper_flag)" false "watcher keeps Material flag after killed entry"
expect "$(pending)" true "watcher keeps unapplied Pastel snapshot"
stop_watcher
select_mode pastel
expect "$(scheme)" DMTDarkPastel "Pastel retry applies Pastel"
expect "$(accent)" "83,132,180" "Pastel retry restores baseline accent"
expect "$(wallpaper_flag)" true "Pastel retry enables wallpaper accent"
expect "$(pending)" false "Pastel retry clears snapshot"
select_mode fixed
expect "$(accent)" "83,132,180" "Fixed after Pastel retry restores accent"
expect "$(wallpaper_flag)" true "Fixed after Pastel retry restores flag"

# A legacy Pastel record only knows the observable pre-Material accent,
# which must still be recoverable when an attempted exit is interrupted.
seed_globals DMTDarkPastel "83,132,180" false
select_mode material
if DMT_STUB_KILL_PARENT=1 "$BIN" --select pastel; then
    fail "interrupted legacy Material exit reported success"
fi
expect "$(accent)" "$TEMPORARY" "aborted legacy exit leaves Material accent"
expect "$(wallpaper_flag)" false "aborted legacy exit leaves Material preference"
sed -i 's/^ColorScheme=.*/ColorScheme=BreezeDark/' "$GLOBALS"
run_watch
expect "$(accent)" "83,132,180" "external legacy exit restores the observable accent"
expect "$(wallpaper_flag)" false "external legacy exit restores the observable preference"
expect "$(recorded)" false "external legacy exit clears baseline"
expect "$(pending)" false "external legacy exit clears snapshot"

# The helper can report success after an external scheme has superseded
# Pastel. Material still owns its temporary values until #75 recovery.
seed_globals DMTDark "83,132,180" false
select_mode material
if DMT_STUB_TRANSITION_VARIANT=BreezeDark "$BIN" --select pastel; then
    fail "superseded Pastel transition reported success"
fi
expect "$(scheme)" BreezeDark "external scheme supersedes Pastel"
expect "$(recorded)" true "superseded Pastel keeps recovery baseline"
run_watch
expect "$(accent)" "83,132,180" "external scheme recovers Material accent"
expect "$(wallpaper_flag)" false "external scheme recovers Material preference"
expect "$(recorded)" false "external recovery clears baseline"
expect "$(pending)" false "external recovery clears snapshot"

# Managed Material -> Pastel killed after either Pastel variant applies must
# finish the Pastel accent from the pending snapshot, keeping the baseline.
for variant in DMTDarkPastel DMTLightPastel; do
    seed_globals DMTDark "83,132,180" false
    select_mode material
    if DMT_STUB_KILL_PARENT=2 DMT_STUB_TRANSITION_VARIANT="$variant" "$BIN" --select pastel; then
        fail "interrupted Material -> Pastel reported success"
    fi
    expect "$(scheme)" "$variant" "helper applied Pastel variant before interruption"
    expect "$(accent)" "$TEMPORARY" "applied Pastel variant keeps Material accent"
    expect "$(wallpaper_flag)" false "applied Pastel variant keeps Material flag"
    expect "$(pending)" true "applied Pastel variant keeps snapshot"
    start_watch
    expect "$(accent)" "83,132,180" "watcher finishes Pastel accent"
    grep -q -- '--accent-color #ff5384b4' "$DMT_STUB_LOG" || fail "watcher did not apply the Pastel accent"
    expect "$(wallpaper_flag)" true "watcher finishes Pastel flag"
    expect "$(pending)" false "watcher clears Pastel snapshot"
    expect "$(recorded)" true "watcher keeps baseline while Pastel"
    stop_watcher
    case "$variant" in
        DMTDarkPastel) fixed_scheme=DMTDark ;;
        DMTLightPastel) fixed_scheme=DMTLight ;;
    esac
    select_mode fixed
    expect "$(scheme)" "$fixed_scheme" "Fixed uses base of applied Pastel variant"
    expect "$(accent)" "83,132,180" "Fixed restores baseline after applied Pastel"
    expect "$(wallpaper_flag)" false "Fixed restores baseline flag after applied Pastel"
done

# The same after-apply finish restores a baseline whose flag was absent.
seed_globals DMTDark "83,132,180" -
select_mode material
if DMT_STUB_KILL_PARENT=2 "$BIN" --select pastel; then
    fail "interrupted Material -> Pastel reported success"
fi
start_watch
expect "$(accent)" "83,132,180" "watcher finishes Pastel accent from absent flag"
expect "$(wallpaper_flag)" true "watcher finishes Pastel flag from absent flag"
stop_watcher
select_mode fixed
expect "$(accent)" "83,132,180" "Fixed restores accent from absent flag"
if has_key "$GLOBALS" accentColorFromWallpaper; then
    fail "Fixed invented a wallpaper flag that was absent"
fi

# An external Pastel variant can also supersede Fixed while DMT is
# applying the deferred accent. Preserve the baseline for the next exit.
for finisher in selector watcher reapply; do
    seed_globals DMTDark "83,132,180" false
    select_mode pastel
    sed -i 's/^AccentColor=.*/AccentColor=50,60,70/' "$GLOBALS"
    visible_accent=50,60,70
    if [ "$finisher" = watcher ]; then
        if DMT_STUB_KILL_PARENT=2 "$BIN" --select fixed; then
            fail "interrupted Fixed transition reported success"
        fi
        expect "$(pending)" true "interrupted Fixed keeps pending snapshot"
        DMT_STUB_ACCENT_VARIANT=DMTLightPastel start_watch
        expect "$(pending)" false "watcher clears superseded Fixed snapshot"
        stop_watcher
    elif [ "$finisher" = reapply ]; then
        if DMT_STUB_SUPERSEDE_REAPPLY=1 "$BIN" --select fixed; then
            fail "superseded Fixed accent reapplication reported success"
        fi
        visible_accent=60,70,80
    else
        if DMT_STUB_ACCENT_VARIANT=DMTLightPastel "$BIN" --select fixed; then
            fail "superseded Fixed accent application reported success"
        fi
    fi
    expect "$(scheme)" DMTLightPastel "external Pastel supersedes Fixed"
    expect "$(accent)" "$visible_accent" "superseded Fixed keeps the current Pastel accent"
    expect "$(recorded)" true "superseded Fixed keeps the pre-dynamic baseline"
    select_mode fixed
    expect "$(scheme)" DMTLight "retry applies Fixed from the current variant"
    expect "$(accent)" "83,132,180" "retry restores the pre-dynamic accent"
    expect "$(wallpaper_flag)" false "retry restores the pre-dynamic preference"
    expect "$(pending)" false "retry clears the superseded snapshot"
done

# A superseded first entry must not leave a baseline that could override
# a manual accent when the user later chooses an external Pastel scheme.
for mode in pastel material; do
    seed_globals DMTDark "$ORIGINAL" false
    if DMT_STUB_TRANSITION_VARIANT=BreezeDark "$BIN" --select "$mode"; then
        fail "superseded first dynamic entry reported success"
    fi
    expect "$(scheme)" BreezeDark "external scheme supersedes first entry"
    expect "$(recorded)" false "superseded first entry retires provisional baseline"
    expect "$(pending)" false "superseded first entry retires temporary snapshot"
    sed -i 's/^ColorScheme=.*/ColorScheme=DMTDarkPastel/; s/^AccentColor=.*/AccentColor=50,60,70/' "$GLOBALS"
    select_mode fixed
    expect "$(accent)" 50,60,70 "external Pastel preserves manual accent on return to Fixed"
    expect "$(wallpaper_flag)" false "external Pastel preserves manual preference on return to Fixed"
done

# A dynamic scheme that did not apply cannot roll back a newer accent.
for mode in pastel material; do
    seed_globals DMTDark "$ORIGINAL" true
    if DMT_STUB_TRANSITION_FAILURE=before-manual "$BIN" --select "$mode"; then
        fail "unapplied dynamic transition reported success"
    fi
    expect "$(scheme)" DMTDark "failed dynamic transition keeps source scheme"
    expect "$(accent)" 50,60,70 "failed dynamic transition keeps newer accent"
    expect "$(wallpaper_flag)" false "failed dynamic transition keeps newer preference"
    expect "$(recorded)" false "failed dynamic transition clears provisional baseline"
    expect "$(pending)" false "failed dynamic transition clears recovery snapshot"
done

echo "accent-transitions: all scenarios passed"
