#!/usr/bin/env bash
set -euo pipefail

native=${DMT_GALLERY_BIN_DIR:-"$HOME/.local/opt/dmt-gallery/bin"}
id_prefix=io.github.Neikon.DMT.Gallery.Flatpak

[[ -n ${WAYLAND_DISPLAY:-} ]] || { echo "Run inside a Wayland session." >&2; exit 1; }
unset DISPLAY
export QT_QPA_PLATFORM=wayland GDK_BACKEND=wayland

check() {
    local label=$1 expected=$2 log
    shift 2
    printf '\n%s\n' "$label"
    if ! log=$(timeout 15s "$@" --smoke 2>&1); then
        printf '%s\n' "$log" >&2
        return 1
    fi
    printf '%s\n' "$log"
    if [[ "$log" != *"$expected"* ]]; then
        printf 'Expected %s.\n' "$expected" >&2
        return 1
    fi
}

qt_expected='Display backend: wayland · QStyle: dmt'
gtk_expected='Display backend: GdkWaylandDisplay'
failed=0

check "Native GTK 4" "$gtk_expected" "$native/dmt-gallery-gtk" || failed=1
check "Native GTK 4 + libadwaita" "$gtk_expected" "$native/dmt-gallery-gtk" --adwaita || failed=1
check "Native Qt Widgets" "$qt_expected" env QT_STYLE_OVERRIDE=DMT "$native/dmt-gallery-widgets" || failed=1
check "Native Qt Quick" "$qt_expected" env QT_STYLE_OVERRIDE=DMT QT_QUICK_CONTROLS_STYLE=org.kde.desktop "$native/dmt-gallery-quick" || failed=1
check "Native Kirigami" "$qt_expected" env QT_STYLE_OVERRIDE=DMT QT_QUICK_CONTROLS_STYLE=org.kde.desktop "$native/dmt-gallery-quick" --kirigami || failed=1

for variant in Gtk4 Adwaita Widgets Quick Kirigami; do
    id="$id_prefix.$variant"
    if ! permissions=$(flatpak info --show-permissions "$id") ||
        ! grep -Fxq 'sockets=wayland;' <<< "$permissions"; then
        printf '%s does not have exactly the Wayland socket.\n' "$id" >&2
        failed=1
        continue
    fi
    if [[ "$variant" == Gtk4 || "$variant" == Adwaita ]]; then
        check "$id" "$gtk_expected" flatpak run --env=GDK_BACKEND=wayland "$id" || failed=1
    elif [[ "$variant" == Widgets ]]; then
        check "$id" "$qt_expected" flatpak run --env=QT_QPA_PLATFORM=wayland --env=QT_STYLE_OVERRIDE=DMT "$id" || failed=1
    else
        check "$id" "$qt_expected" flatpak run --env=QT_QPA_PLATFORM=wayland \
            --env=QT_STYLE_OVERRIDE=DMT --env=QT_QUICK_CONTROLS_STYLE=org.kde.desktop "$id" || failed=1
    fi
done

exit "$failed"
