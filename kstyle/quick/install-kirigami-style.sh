#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-2.0-or-later
set -euo pipefail

kirigami=$1
destination=$2
style_sources=$3
style="$destination/styles/org.neikon.dmt"

mkdir -p "$style"
# Kirigami resolves style files relative to the loaded module. In a separate
# prefix, forward the stock module to the matching runtime without copying it.
if [[ "${4:-$destination}" != "$kirigami" ]]; then
    for entry in "$kirigami"/*; do
        name=${entry##*/}
        [[ $name == styles || -e "$destination/$name" ]] || ln -sfnT "$entry" "$destination/$name"
    done
    for entry in "$kirigami"/styles/*; do
        name=${entry##*/}
        [[ $name == org.neikon.dmt || -e "$destination/styles/$name" ]] || ln -sfnT "$entry" "$destination/styles/$name"
    done
fi
if [[ -f "$kirigami/styles/org.kde.desktop/Theme.qml" ]]; then
    ln -sfnT "$kirigami/styles/org.kde.desktop/Theme.qml" "$style/Theme.qml"
fi
install -m 644 -t "$style" "$style_sources/"*.qml
