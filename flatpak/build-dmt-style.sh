#!/usr/bin/env bash
set -euo pipefail

# Build one installable KDE style extension bundle for DMT.
# Usage: build-dmt-style.sh KDE_BRANCH OUTPUT_DIRECTORY [REPO_DIRECTORY]
# KDE_BRANCH is 6.10 or 6.11. The bundle installs dmt6.so into the
# org.kde.KStyle extension point, together with the optional Quick style.
# KDE apps using the matching runtime can load DMT without bundling it.
# Requires flatpak and the matching org.kde.Sdk / org.kde.Platform.
# With REPO_DIRECTORY, export into that persistent repo instead of a
# throwaway one (the Pages repo holds both branches); sign the bundle
# when FLATPAK_GPG_SIGN names a GPG key id.
branch=${1:?Usage: build-dmt-style.sh KDE_BRANCH OUTPUT_DIRECTORY [REPO_DIRECTORY]}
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
if [[ -n "${3:-}" ]]; then
    repo=$(realpath -m -- "$3")
    mkdir -p "$repo"
else
    repo="$work/repo"
fi

flatpak build-init --type=extension "$build_dir" org.kde.KStyle.DMT \
    org.kde.Sdk org.kde.Platform "$branch"

# Build only the Qt 6 style target from the merged DMT sources in this
# checkout, then place the style files in the extension root.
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
install -Dm644 -t /usr/share/runtime/lib/plugins/DMT/qml/org/neikon/dmt \
    "$1/kstyle/quick/org/neikon/dmt/qmldir" "$1/kstyle/quick/org/neikon/dmt/"*.qml \
    "$1/kstyle/quick/org/neikon/dmt/"*.qsb
kirigami="$(qtpaths --query QT_INSTALL_QML)/org/kde/kirigami"
bash "$1/kstyle/quick/install-kirigami-style.sh" "$kirigami" \
    /usr/share/runtime/lib/plugins/DMT/qml/org/kde/kirigami "$1/kstyle/quick/kirigami"
platform=kf6/kirigami/platform
test -f "/usr/lib/plugins/$platform/org.kde.desktop.so"
mkdir -p "/usr/share/runtime/lib/plugins/DMT/$platform"
ln -s "/usr/lib/plugins/$platform/org.kde.desktop.so" \
    "/usr/share/runtime/lib/plugins/DMT/$platform/org.neikon.dmt.so"
SDK

test -f "$build_dir/files/styles/dmt6.so"
test -L "$build_dir/files/kf6/kirigami/platform/org.neikon.dmt.so"
for file in "$source_dir/kstyle/quick/org/neikon/dmt/"{qmldir,*.qml,*.qsb}; do
    cmp "$file" "$build_dir/files/qml/org/neikon/dmt/${file##*/}"
done

export_args=()
bundle_args=()
if [[ -n "${FLATPAK_GPG_SIGN:-}" ]]; then
    export_args+=(--gpg-sign "$FLATPAK_GPG_SIGN")
    bundle_args+=(--gpg-sign "$FLATPAK_GPG_SIGN")
fi
flatpak build-export --runtime "$repo" "${export_args[@]}" "$build_dir" "$branch"
flatpak build-bundle --runtime "$repo" "${bundle_args[@]}" \
    "$output/org.kde.KStyle.DMT-$branch-x86_64.flatpak" \
    org.kde.KStyle.DMT "$branch"
test -f "$output/org.kde.KStyle.DMT-$branch-x86_64.flatpak"
