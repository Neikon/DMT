#!/usr/bin/env python3
"""Apply a DMT variant's extra settings that Plasma's look-and-feel engine ignores.

Plasma's KLookAndFeelManager only applies a fixed set of keys from a
look-and-fel package's `defaults` (color scheme, widget style, icon theme,
plasma theme, window decoration library, fonts, splash, cursor). Everything
else in the variant templates -- dmtrc/darklyrc opacities, KWin effects,
panel view in plasmashellrc, kdeglobals extras -- is silently ignored when
you pick a Global Theme in System Settings, so it is applied here instead.

Usage (from the DMT checkout), after selecting the theme in System Settings:

    python3 tools/dmt-apply-variant.py frosty [--no-restart]

The panel layout itself is handled separately by dmt-apply-panel.py, and
the panel's pinned apps (launchers=) are never touched by either tool.
"""
import argparse
import datetime
import os
import pathlib
import re
import shutil
import subprocess
import sys

VARIANTS = ("dark", "light", "frosty", "tokamak", "material")

# Settings shared by every variant. Kept here (not in lookandfeel/defaults)
# because the look-and-feel engine ignores these keys.
SHARED_EXTRAS = """\
[kdeglobals][KDE]
contrast=7
frameContrast=0.2
unionStyle=tokamak

[kdeglobals][Plugins]
dmtmotionEnabled=true

[kwinrc][Effect-dmtmotion]
VeilEnabled=false

[kwinrc][Plugins]
better_blur_dxEnabled=true
blurEnabled=false
dialogparentEnabled=false
dmtmotionEnabled=true
maximizeEnabled=false
squashEnabled=false

[kwinrc][Effect-better-blur-dx]
BlurDecorations=true
BlurDocks=true
BlurMatching=false
BlurMenus=true
BlurNonMatching=true
BlurStrength=12
CornerRadius=12
WindowClasses=

[kwinrc][org.kde.kdecoration2]
ButtonsOnLeft=M
ButtonsOnRight=IAX
"""

SECTION_RE = re.compile(r"^\[(.+)\]$")
KEY_RE = re.compile(r"^([^=\[\s]+)=(.*)$")


def parse_template(text):
    """Yield (config_file, section, key, value) from [file][section] blocks."""
    file = section = None
    for line in text.splitlines():
        m = SECTION_RE.match(line)
        if m:
            inner = m.group(1)
            if "][" not in inner:
                file = section = None
                continue
            file, section = inner.split("][", 1)
            continue
        km = KEY_RE.match(line)
        if km and file and section is not None:
            yield file, section, km.group(1), km.group(2)


def merge_into(config_dir, entries, backup_dir):
    """Merge (file, section, key, value) entries into ~/.config files."""
    by_file = {}
    for file, section, key, value in entries:
        by_file.setdefault(file, {}).setdefault(section, {})[key] = value

    for file, sections in by_file.items():
        path = config_dir / file
        lines = path.read_text().splitlines() if path.is_file() else []

        # Index existing sections: name -> (header_index, [line indices])
        wanted = set(sections)
        current = None
        seen = {}
        for i, line in enumerate(lines):
            m = SECTION_RE.match(line)
            if m:
                current = m.group(1)
                if current in wanted:
                    seen.setdefault(current, []).append(i)

        def find_key(section, key):
            for header in seen.get(section, []):
                j = header + 1
                while j < len(lines) and not SECTION_RE.match(lines[j]):
                    km = KEY_RE.match(lines[j])
                    if km and km.group(1) == key:
                        return j
                    j += 1
            return None

        # Replace existing keys in place.
        for section, items in sections.items():
            for key, value in items.items():
                idx = find_key(section, key)
                if idx is not None:
                    lines[idx] = f"{key}={value}"

        # Append missing keys to their sections (tracked insertion points).
        insert_at = {}
        for section, header_idxs in seen.items():
            end = next(
                (j for j in range(header_idxs[-1] + 1, len(lines)) if SECTION_RE.match(lines[j])),
                len(lines),
            )
            insert_at[section] = end
        additions = []
        for section, items in sections.items():
            missing = [(k, v) for k, v in items.items() if find_key(section, k) is None]
            if not missing:
                continue
            if section in insert_at:
                additions.append((insert_at[section], [f"{k}={v}" for k, v in missing]))
            else:
                additions.append((len(lines), [f"[{section}]"] + [f"{k}={v}" for k, v in missing]))
        for pos, new_lines in sorted(additions, reverse=True):
            lines[pos:pos] = new_lines

        if path.is_file():
            backup_dir.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(path, backup_dir / f"{path.name}-backup-{datetime.datetime.now():%Y%m%d-%H%M%S}")
        path.write_text("\n".join(lines) + "\n")


def find_template(name):
    """Locate a lookandfeel template in the checkout or the installed prefix."""
    here = pathlib.Path(__file__).resolve().parent
    candidates = [here.parent / "lookandfeel" / name, here.parent / "share" / "dmt" / "variants" / name]
    bases = []
    if os.environ.get("XDG_DATA_HOME"):
        bases.append(pathlib.Path(os.environ["XDG_DATA_HOME"]))
    bases.append(pathlib.Path.home() / ".local" / "share")
    bases += [pathlib.Path(p) for p in os.environ.get("XDG_DATA_DIRS", "/usr/local/share:/usr/share").split(":") if p]
    candidates += [b / "dmt" / "variants" / name for b in bases]
    return next((c for c in candidates if c.is_file()), None)


def apply_variant(variant, restart=False):
    entries = list(parse_template(SHARED_EXTRAS))
    template_path = find_template(f"dmtrc-{variant}")
    if template_path is not None:
        entries += list(parse_template(template_path.read_text()))
    backup_dir = pathlib.Path.home() / ".local" / "share" / "dmt"
    merge_into(pathlib.Path.home() / ".config", entries, backup_dir)

    # Ask KWin to re-read kwinrc (effects/decoration) and DMT style to reparse dmtrc.
    for bus_args in (
        ["gdbus", "call", "--session", "--dest", "org.kde.KWin", "--object-path", "/KWin",
         "--method", "org.kde.KWin.reloadConfig"],
        ["gdbus", "call", "--session", "--dest", "org.kde.KWin", "--object-path", "/Effects",
         "--method", "org.kde.kwin.Effects.reconfigureEffect", "dmtmotion"],
    ):
        if shutil.which(bus_args[0]):
            subprocess.run(bus_args, check=False, capture_output=True)

    if restart:
        subprocess.run(["systemctl", "--user", "restart", "plasma-plasmashell.service"], check=False)
    return backup_dir


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("variant", choices=VARIANTS, help="variant to apply")
    parser.add_argument("--no-restart", action="store_true", help="do not restart plasmashell")
    args = parser.parse_args()
    backup_dir = apply_variant(args.variant, restart=not args.no_restart)
    print(f"variant '{args.variant}' extra settings applied; backups in {backup_dir}")


if __name__ == "__main__":
    main()
