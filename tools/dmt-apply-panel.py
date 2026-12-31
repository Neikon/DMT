#!/usr/bin/env python3
"""Apply the DMT panel layout, preserving the user's pinned apps (launchers).

Replaces the panel containment block in plasma-org.kde.plasma.desktop-appletsrc
with lookandfeel/panel-layout, substituting the current `launchers=` value.
Backs up the previous file first. Run from the DMT checkout:

    python3 tools/dmt-apply-panel.py [--appletsrc PATH] [--no-restart]
"""
import argparse
import datetime
import pathlib
import shutil
import subprocess
import sys

def current_launchers(text):
    """Return the current launchers= value, or None if the panel defines none.

    Panel icons are never configured by DMT templates: when the current panel
    has no launchers=, the applied layout must not invent one either.
    """
    for line in text.splitlines():
        if line.startswith("launchers=") and line != "launchers=":
            return line[len("launchers="):]
    return None


def panel_block(text):
    lines = text.splitlines()
    # The panel is the containment whose plugin is org.kde.panel; find its header.
    start = None
    for i, line in enumerate(lines):
        if line == "plugin=org.kde.panel":
            for j in range(i, -1, -1):
                if lines[j].startswith("[Containments][") and lines[j].endswith("]"):
                    start = j
                    break
            break
    if start is None:
        return None, None
    # Replace the whole panel: every section belonging to this containment,
    # up to the next section that does not start with its header prefix.
    panel_prefix = lines[start].split("]")[0] + "]"
    end = next(
        (i for i in range(start + 1, len(lines))
         if lines[i].startswith("[") and not lines[i].startswith(panel_prefix)),
        len(lines),
    )
    return start, end


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--appletsrc", default=str(pathlib.Path.home() / ".config" / "plasma-org.kde.plasma.desktop-appletsrc"))
    parser.add_argument("--no-restart", action="store_true")
    args = parser.parse_args()

    appletsrc = pathlib.Path(args.appletsrc)
    template = pathlib.Path(__file__).resolve().parent.parent / "lookandfeel" / "panel-layout"
    if not template.is_file():
        sys.exit(f"panel layout template not found: {template}")
    if not appletsrc.is_file():
        sys.exit(f"appletsrc not found: {appletsrc}")

    old = appletsrc.read_text()
    start, end = panel_block(old)
    if start is None:
        sys.exit("no panel containment found in appletsrc")

    backup = pathlib.Path.home() / ".local" / "share" / "dmt" / f"appletsrc-backup-{datetime.datetime.now():%Y%m%d-%H%M%S}"
    backup.parent.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(appletsrc, backup)

    layout_lines = template.read_text().splitlines()
    launchers = current_launchers(old)
    if launchers is None:
        layout_lines = [l for l in layout_lines if not l.startswith("launchers=")]
    else:
        layout_lines = [l.replace("__DMT_LAUNCHERS__", launchers) for l in layout_lines]
    layout = "\n".join(layout_lines)
    lines = old.splitlines()
    new = "\n".join(lines[:start] + layout.rstrip().splitlines() + lines[end:]) + "\n"
    appletsrc.write_text(new)
    print(f"panel layout applied (launchers preserved); backup: {backup}")

    if not args.no_restart:
        subprocess.run(["systemctl", "--user", "restart", "plasma-plasmashell.service"], check=False)


if __name__ == "__main__":
    main()
