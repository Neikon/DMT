#!/usr/bin/env bash
set -euo pipefail

gallery=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
source_dir=$(cd "$gallery/../.." && pwd)
output=$(realpath -m -- "${1:?Usage: build-flatpaks.sh OUTPUT_DIRECTORY}")
mkdir -p "$output"
work=$(mktemp -d "$output/.build.XXXXXX")
trap 'rm -rf -- "$work"' EXIT
id_prefix=io.github.Neikon.DMT.Gallery.Flatpak

finish_app() {
    local app=$1 id=$2 title=$3 program=$4 mode=${5:-}
    local name="DMT Gallery · $title (Flatpak)"
    local command="$app/files/bin/gallery"
    local desktop="$app/files/share/applications/$id.desktop"
    local icon="$app/files/share/icons/hicolor/scalable/apps/$id.svg"

    mkdir -p "$(dirname "$desktop")" "$(dirname "$icon")"
    gzip -dc "$source_dir/kstyle/config/sc-apps-dmt-settings.svgz" > "$icon"
    printf '[Desktop Entry]\nType=Application\nName=%s\nExec=gallery\nIcon=%s\nCategories=Development;\nTerminal=false\n' \
        "$name" "$id" > "$desktop"
    printf '#!/bin/sh\nexec /app/bin/%s %s "$@"\n' "$program" "$mode" > "$command"
    chmod +x "$command"

    flatpak build-finish --no-inherit-permissions --socket=wayland --device=dri \
        --env=QT_PLUGIN_PATH=/app/lib/qt6/plugins --command=gallery "$app"
    flatpak build-export "$work/repo" "$app"
    flatpak build-bundle "$work/repo" "$output/$id.flatpak" "$id" master
}

for variant in Gtk4 Adwaita; do
    id="$id_prefix.$variant"
    app="$work/$variant"
    flatpak build-init "$app" "$id" org.gnome.Platform org.gnome.Platform 50
    install -Dm755 "$gallery/gtk.py" "$app/files/bin/dmt-gallery-gtk"
    if [[ "$variant" == Adwaita ]]; then
        finish_app "$app" "$id" "GTK 4 + libadwaita" dmt-gallery-gtk --adwaita
    else
        finish_app "$app" "$id" "GTK 4" dmt-gallery-gtk
    fi
done

# Compile both Qt galleries and the test copy of DMT against the KDE runtime ABI.
qt_app="$work/Widgets"
flatpak build-init "$qt_app" "$id_prefix.Widgets" org.kde.Sdk org.kde.Platform 6.11
flatpak build --filesystem="$source_dir:ro" --filesystem="$work" "$qt_app" \
    bash -se -- "$source_dir" "$work" "${DMT_BUILD_JOBS:-2}" <<'SDK'
cmake -S "$1/tools/gallery" -B "$2/qt" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/app
cmake --build "$2/qt" --parallel "$3"
cmake --install "$2/qt"
rm /app/bin/dmt-gallery-gtk
cmake -S "$1" -B "$2/style" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/app \
    -DBUILD_QT5=OFF -DBUILD_QT6=ON -DWITH_DECORATIONS=OFF -DFOR_FLATPAK=ON -DBUILD_TESTING=OFF
cmake --build "$2/style" --target darkly6 --parallel "$3"
install -Dm755 "$2/style/bin/dmt6.so" /app/lib/qt6/plugins/styles/dmt6.so
SDK

for variant in Quick Kirigami; do
    id="$id_prefix.$variant"
    app="$work/$variant"
    flatpak build-init "$app" "$id" org.kde.Sdk org.kde.Platform 6.11
    install -Dm755 "$qt_app/files/bin/dmt-gallery-quick" "$app/files/bin/dmt-gallery-quick"
    install -Dm755 "$qt_app/files/lib/qt6/plugins/styles/dmt6.so" "$app/files/lib/qt6/plugins/styles/dmt6.so"
    if [[ "$variant" == Kirigami ]]; then
        finish_app "$app" "$id" Kirigami dmt-gallery-quick --kirigami
    else
        finish_app "$app" "$id" "Qt Quick" dmt-gallery-quick
    fi
done

rm "$qt_app/files/bin/dmt-gallery-quick"
finish_app "$qt_app" "$id_prefix.Widgets" "Qt Widgets" dmt-gallery-widgets
