#!/usr/bin/env bash
# Regression test for #73: preflight rejects conflicting destinations before
# CMake runs or the prefix is written, and normal install/reinstall/uninstall
# still work. CMake is stubbed to materialise the installed files.
set -euo pipefail

src=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
tmp=$(mktemp -d)
trap 'rm -r -- "$tmp"' EXIT

stub="$tmp/stub"
mkdir -p "$stub/bin" "$tmp/state"
cat > "$stub/bin/cmake" <<'STUB'
#!/usr/bin/env bash
set -euo pipefail
printf '%s\n' "$*" >> "$DMT_STUB_LOG"
prefix=""
for arg in "$@"; do
    case "$arg" in
        -DCMAKE_INSTALL_PREFIX=*) prefix=${arg#*=} ;;
    esac
done
if [[ -n "$prefix" ]]; then
    printf '%s' "$prefix" > "$DMT_STUB_STATE/prefix"
fi
if [[ ${1:-} == --install ]]; then
    prefix=$(<"$DMT_STUB_STATE/prefix")
    for rel in \
        share/applications/io.github.Neikon.DMT.Settings.desktop \
        share/applications/dmtstyleconfig.desktop \
        share/applications/kcm_dmtdecoration.desktop \
        share/color-schemes/DMTDark.colors \
        share/color-schemes/DMTLight.colors \
        share/color-schemes/DMTDarkPastel.colors \
        share/color-schemes/DMTLightPastel.colors \
        "share/icons/DMT-Tokamak Light" \
        "share/icons/DMT-Tokamak Dark" \
        share/icons/hicolor/scalable/apps/dmt-settings.svgz \
        share/kstyle/themes/dmt.themerc \
        share/kwin/effects/dmtmotion \
        share/locale/de/LC_MESSAGES/darkly_style_config.mo \
        share/locale/fr/LC_MESSAGES/darkly_style_config.mo \
        share/locale/ja/LC_MESSAGES/darkly_style_config.mo \
        share/locale/ko/LC_MESSAGES/darkly_style_config.mo \
        share/locale/zh_CN/LC_MESSAGES/darkly_style_config.mo \
        share/locale/zh_TW/LC_MESSAGES/darkly_style_config.mo \
        share/dmt/variants \
        share/plasma/desktoptheme/dmt \
        share/plasma/look-and-feel/io.github.Neikon.DMT.dark \
        share/plasma/look-and-feel/io.github.Neikon.DMT.light \
        bin/dmt-settings6 bin/dmt-material-colors \
        etc/xdg/autostart/dmt-material-colors.desktop; do
        mkdir -p -- "$(dirname -- "$prefix/$rel")"
        touch -- "$prefix/$rel"
    done
fi
STUB
chmod +x "$stub/bin/cmake"

fail() { printf 'FAIL: %s\n' "$*" >&2; exit 1; }
home=""; data=""; config=""; prefix=""; log=""

setup_home() {
    home="$tmp/$1"
    data="$home/data"; config="$home/config"; prefix="$home/.local/opt/dmt"
    log="$tmp/$1.cmake.log"
    mkdir -p -- "$home" "$data" "$config"
    : > "$log"
}

run_install() {
    HOME="$home" XDG_DATA_HOME="$data" XDG_CONFIG_HOME="$config" \
        DMT_BUILD_DIR="$home/build" DMT_STUB_LOG="$log" DMT_STUB_STATE="$tmp/state" \
        PATH="$stub/bin:$PATH" bash "$src/install.sh" "$@"
}

expect_failure() {
    if run_install; then fail "$1: install unexpectedly succeeded"; fi
    [[ ! -s "$log" ]] || fail "$1: CMake ran despite conflict"
    [[ ! -e "$prefix" ]] || fail "$1: prefix was created despite conflict"
}

# Normal install, reinstall (exact owned symlinks preserved), uninstall.
setup_home normal
run_install qt6
[[ -L "$data/plasma/desktoptheme/dmt" ]] || fail 'normal: desktoptheme link missing'
[[ -L "$data/dmt/variants" ]] || fail 'normal: variants link missing'
[[ $(readlink -- "$data/plasma/desktoptheme/dmt") == "$prefix/share/plasma/desktoptheme/dmt" ]] || fail 'normal: desktoptheme link target wrong'
[[ -L "$home/.local/bin/dmt-settings6" ]] || fail 'normal: helper link missing'
[[ -L "$config/autostart/dmt-material-colors.desktop" ]] || fail 'normal: autostart link missing'
[[ -f "$config/plasma-workspace/env/dmt.sh" ]] || fail 'normal: hook missing'
run_install qt6
[[ $(readlink -- "$data/plasma/desktoptheme/dmt") == "$prefix/share/plasma/desktoptheme/dmt" ]] || fail 'reinstall: link changed'
run_install --uninstall
[[ ! -e "$data/plasma/desktoptheme/dmt" && ! -L "$data/plasma/desktoptheme/dmt" ]] || fail 'uninstall: link left behind'
[[ ! -e "$prefix" && ! -e "$config/plasma-workspace/env/dmt.sh" ]] || fail 'uninstall: prefix/hook left behind'

# Existing directory: no nested link, directory intact.
setup_home dir
mkdir -p -- "$data/plasma/desktoptheme/dmt"
printf sentinel > "$data/plasma/desktoptheme/dmt/keep"
expect_failure dir
[[ -d "$data/plasma/desktoptheme/dmt" && ! -e "$data/plasma/desktoptheme/dmt/dmt" ]] || fail 'dir: nested link created'
[[ $(<"$data/plasma/desktoptheme/dmt/keep") == sentinel ]] || fail 'dir: sentinel modified'

# Existing regular file: intact.
setup_home file
mkdir -p -- "$data/color-schemes"
printf sentinel > "$data/color-schemes/DMTDark.colors"
expect_failure file
[[ $(<"$data/color-schemes/DMTDark.colors") == sentinel ]] || fail 'file: regular file modified'

# Foreign symlink: intact.
setup_home foreign
mkdir -p -- "$data/plasma/look-and-feel"
printf foreign > "$tmp/foreign-target"
ln -s -- "$tmp/foreign-target" "$data/plasma/look-and-feel/io.github.Neikon.DMT.dark"
expect_failure foreign
[[ $(readlink -- "$data/plasma/look-and-feel/io.github.Neikon.DMT.dark") == "$tmp/foreign-target" ]] || fail 'foreign: symlink replaced'
[[ $(<"$tmp/foreign-target") == foreign ]] || fail 'foreign: target modified'

# Dangling symlink: intact.
setup_home dangling
mkdir -p -- "$data/color-schemes"
ln -s -- "$data/color-schemes/missing" "$data/color-schemes/DMTDark.colors"
expect_failure dangling
[[ -L "$data/color-schemes/DMTDark.colors" ]] || fail 'dangling: symlink removed'

# Symlinked parent: external tree untouched.
setup_home parent
mkdir -p -- "$tmp/external"
ln -s -- "$tmp/external" "$data/plasma"
expect_failure parent
[[ -z "$(ls -A -- "$tmp/external")" ]] || fail 'parent: link created through symlinked parent'

# The configured data root can have a trailing slash.
setup_home data-root
rmdir -- "$data"
printf sentinel > "$data"
data="$data/"
expect_failure data-root
[[ $(<"${data%/}") == sentinel ]] || fail 'data-root: regular file modified'

# A blocked path above the data root also prevents registration.
setup_home data-ancestor
printf sentinel > "$home/blocked"
data="$home/blocked/share"
expect_failure data-ancestor
[[ $(<"$home/blocked") == sentinel ]] || fail 'data-ancestor: regular file modified'

# The hook uses the same parent checks as exposed links.
setup_home hook-parent-file
touch -- "$config/plasma-workspace"
expect_failure hook-parent-file

setup_home hook-parent-link
ln -s -- "$tmp/external" "$config/plasma-workspace"
expect_failure hook-parent-link
[[ ! -e "$tmp/external/env" ]] || fail 'hook-parent-link: hook written through symlink'

# Helper destination as regular file: intact.
setup_home helper
mkdir -p -- "$home/.local/bin"
printf sentinel > "$home/.local/bin/dmt-settings6"
expect_failure helper
[[ $(<"$home/.local/bin/dmt-settings6") == sentinel ]] || fail 'helper: regular file modified'

# Pre-existing exact owned symlink is preserved by a successful install.
setup_home owned
mkdir -p -- "$data/plasma/desktoptheme"
ln -s -- "$prefix/share/plasma/desktoptheme/dmt" "$data/plasma/desktoptheme/dmt"
run_install qt6
[[ $(readlink -- "$data/plasma/desktoptheme/dmt") == "$prefix/share/plasma/desktoptheme/dmt" ]] || fail 'owned: exact symlink not preserved'

printf '%s\n' 'install-test: all cases passed'
