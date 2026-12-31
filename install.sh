#!/usr/bin/env bash
set -euo pipefail

src=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
prefix="$HOME/.local/opt/dmt"
data="${XDG_DATA_HOME:-$HOME/.local/share}"
config="${XDG_CONFIG_HOME:-$HOME/.config}"
hook="$config/plasma-workspace/env/dmt.sh"
build="${DMT_BUILD_DIR:-$src/build-dmt}"

# Only these entries are exposed to the desktop. Everything else lives in the DMT prefix.
entries=(
    applications/io.github.Neikon.DMT.Settings.desktop
    applications/dmtstyleconfig.desktop
    applications/kcm_dmtdecoration.desktop
    color-schemes/DMTDark.colors
    color-schemes/DMTLight.colors
    color-schemes/DMTDarkPastel.colors
    color-schemes/DMTLightPastel.colors
    "icons/DMT-Tokamak Light"
    "icons/DMT-Tokamak Dark"
    icons/hicolor/scalable/apps/dmt-settings.svgz
    kstyle/themes/dmt.themerc
    kwin/effects/dmtmotion
    locale/de/LC_MESSAGES/darkly_style_config.mo
    locale/fr/LC_MESSAGES/darkly_style_config.mo
    locale/ja/LC_MESSAGES/darkly_style_config.mo
    locale/ko/LC_MESSAGES/darkly_style_config.mo
    locale/zh_CN/LC_MESSAGES/darkly_style_config.mo
    locale/zh_TW/LC_MESSAGES/darkly_style_config.mo
    dmt/variants
    plasma/desktoptheme/dmt
    plasma/look-and-feel/io.github.Neikon.DMT.dark
    plasma/look-and-feel/io.github.Neikon.DMT.light
)

# Shared destination lists: every exposed link is preflighted and created
# from these, so install, reinstall and uninstall agree on the targets.
link_src=()
link_dst=()
link_root=()
for entry in "${entries[@]}"; do
    link_src+=("$prefix/share/$entry")
    link_dst+=("$data/$entry")
    link_root+=("$data")
done
for helper in dmt-settings6 dmt-material-colors; do
    link_src+=("$prefix/bin/$helper")
    link_dst+=("$HOME/.local/bin/$helper")
    link_root+=("$HOME/.local/bin")
done
link_src+=("$prefix/etc/xdg/autostart/dmt-material-colors.desktop")
link_dst+=("$config/autostart/dmt-material-colors.desktop")
link_root+=("$config")

# Refuse to write through conflicting parents inside the registration root.
preflight_parent() {
    local destination=$1 root parent
    root=$(dirname -- "$2/.dmt-root")
    parent=$(dirname -- "$destination")
    while [[ ! -d "$parent" || "$parent" == "$root" || "$parent" == "${root%/}"/* ]]; do
        if [[ -L "$parent" || ( -e "$parent" && ! -d "$parent" ) ]]; then
            printf 'DMT destination parent is already in use: %s\n' "$parent" >&2
            return 1
        fi
        [[ "$parent" == / || "$parent" == . ]] && break
        parent=$(dirname -- "$parent")
    done
}

preflight_destination() {
    local source=$1 destination=$2 root=$3
    preflight_parent "$destination" "$root" || return 1
    if [[ -L "$destination" && $(readlink -- "$destination") == "$source" ]]; then
        return 0
    fi
    if [[ -L "$destination" || -e "$destination" ]]; then
        printf 'DMT destination is already in use: %s\n' "$destination" >&2
        return 1
    fi
}

link_entry() {
    local source=$1 destination=$2
    if [[ $(readlink -- "$destination") == "$source" ]]; then
        return 0
    fi
    if [[ ! -e "$source" ]]; then
        printf 'DMT source is missing: %s\n' "$source" >&2
        return 1
    fi
    if [[ -L "$destination" || -e "$destination" ]]; then
        printf 'DMT destination is already in use: %s\n' "$destination" >&2
        return 1
    fi
    mkdir -p -- "$(dirname -- "$destination")"
    # --no-target-directory: never nest a link inside an existing directory.
    ln -s --no-target-directory -- "$source" "$destination"
}

if [[ ${1:-} == --uninstall ]]; then
    for i in "${!link_dst[@]}"; do
        if [[ $(readlink -- "${link_dst[$i]}") == "${link_src[$i]}" ]]; then
            rm -- "${link_dst[$i]}"
        fi
    done
    if [[ -f "$hook" ]] && [[ $(head -n 1 -- "$hook") == '# Installed by DMT' ]]; then
        rm -- "$hook"
    fi
    if [[ -f "$prefix/.dmt-install" ]]; then
        rm -r -- "$prefix"
    fi
    exit 0
fi

if [[ $# -gt 1 || ( $# -eq 1 && $1 != qt6 ) ]]; then
    printf '%s\n' 'Usage: ./install.sh [qt6 | --uninstall]' >&2
    exit 2
fi
if [[ -L "$prefix" || ( -e "$prefix" && ! -f "$prefix/.dmt-install" ) ]]; then
    printf 'DMT installation path is already in use: %s\n' "$prefix" >&2
    exit 1
fi
if [[ -L "$hook" || ( -e "$hook" && ! -f "$hook" ) || ( -f "$hook" && $(head -n 1 -- "$hook") != '# Installed by DMT' ) ]]; then
    printf 'DMT environment hook is already in use: %s\n' "$hook" >&2
    exit 1
fi

preflight_parent "$hook" "$config" || exit 1
for i in "${!link_dst[@]}"; do
    preflight_destination "${link_src[$i]}" "${link_dst[$i]}" "${link_root[$i]}" || exit 1
done

cmake -S "$src" -B "$build" -DCMAKE_BUILD_TYPE=Release \
    -DBUILD_QT6=ON -DWITH_DECORATIONS=ON \
    -DCMAKE_INSTALL_PREFIX="$prefix" -DKDE_INSTALL_QTPLUGINDIR=lib/qt6/plugins \
    -DKDE_INSTALL_AUTOSTARTDIR=etc/xdg/autostart
cmake --build "$build" --parallel "${DMT_BUILD_JOBS:-2}"
mkdir -p -- "$prefix"
touch -- "$prefix/.dmt-install"
cmake --install "$build"

for i in "${!link_dst[@]}"; do
    link_entry "${link_src[$i]}" "${link_dst[$i]}" || exit 1
done
mkdir -p -- "$(dirname -- "$hook")"
cat > "$hook" <<'ENV'
# Installed by DMT
export QT_PLUGIN_PATH="$HOME/.local/opt/dmt/lib/qt6/plugins${QT_PLUGIN_PATH:+:$QT_PLUGIN_PATH}"
ENV
printf '%s\n' 'DMT installed. Sign out and back in, then select DMT Dark or DMT Light in Global Theme.'
