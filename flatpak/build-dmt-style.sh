#!/usr/bin/env bash
set -euo pipefail

# Build one installable KDE style extension bundle for DMT.
# Usage: build-dmt-style.sh KDE_BRANCH OUTPUT_DIRECTORY
# KDE_BRANCH is 6.10 or 6.11. The bundle installs dmt6.so into the
# org.kde.KStyle extension point (styles/), so KDE apps using the matching
# org.kde.Platform runtime can load DMT without bundling the plugin.
# Requires flatpak and the matching org.kde.Sdk / org.kde.Platform.
branch=${1:?Usage: build-dmt-style.sh KDE_BRANCH OUTPUT_DIRECTORY}
case "$branch" in
    6.10|6.11) ;;
    *) printf 'Unsupported KDE branch: %s (expected 6.10 or 6.11)\n' "$branch" >&2; exit 2 ;;
esac
if [[ "$(uname -m)" != x86_64 ]]; then
    printf 'This script builds x86_64 bundles only (host is %s)\n' "$(uname -m)" >&2
    exit 2
fi

script_dir=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
source_dir=$(cd "$script_dir/.." && pwd)
output=$(realpath -m -- "${2:?Missing output directory}")
mkdir -p "$output"
work=$(mktemp -d "$output/.build.XXXXXX")
trap 'rm -rf -- "$work"' EXIT
build_dir="$work/org.kde.KStyle.DMT"
repo="$work/repo"

flatpak build-init --type=extension "$build_dir" org.kde.KStyle.DMT \
    org.kde.Sdk org.kde.Platform "$branch"

# Build only the Qt 6 style target from the merged DMT sources in this
# checkout, then place the single plugin where the extension root maps to
# files/styles/ in the bundle. Do not cmake --install the whole tree: that
# would also ship the Plasma desktop theme and locale files.
flatpak build --filesystem="$source_dir:ro" --filesystem="$work" "$build_dir" \
    bash -se -- "$source_dir" "$work" "${DMT_BUILD_JOBS:-2}" <<'SDK'
cmake -S "$1" -B "$2/build" -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX=/usr/share/runtime/lib/plugins/DMT \
    -DQT_PLUGINS_DIR=/usr/share/runtime/lib/plugins/DMT \
    -DBUILD_QT5=OFF -DBUILD_QT6=ON -DWITH_DECORATIONS=OFF \
    -DFOR_FLATPAK=ON -DBUILD_TESTING=OFF
cmake --build "$2/build" --target darkly6 --parallel "$3"
install -Dm755 "$2/build/bin/dmt6.so" \
    /usr/share/runtime/lib/plugins/DMT/styles/dmt6.so
SDK

# The bundle must contain exactly the style plugin, nothing else.
test -f "$build_dir/files/styles/dmt6.so"
if [[ "$(find "$build_dir/files" -type f | wc -l)" -ne 1 ]]; then
    printf 'Extension unexpectedly contains files other than styles/dmt6.so\n' >&2
    find "$build_dir/files" -type f >&2
    exit 1
fi

flatpak build-export --runtime "$repo" "$build_dir" "$branch"
flatpak build-bundle --runtime "$repo" \
    "$output/org.kde.KStyle.DMT-$branch-x86_64.flatpak" \
    org.kde.KStyle.DMT "$branch"
test -f "$output/org.kde.KStyle.DMT-$branch-x86_64.flatpak"
