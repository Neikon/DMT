#!/usr/bin/env python3
"""Stamp VERSION and packaging/dmt.spec as YY.MM.DD.minor.

Usage:
    stamp-version.py YYYY-MM-DD COUNTER [REPO_PATH]

DATE is the UTC day, passed explicitly; COUNTER is the zero-based merge
ordinal for that day. REPO_PATH defaults to the repo containing this script.
The caller decides the ordinal, commits both files, and integrates this
into workflows. On any invalid input or current-version mismatch, both
files are left untouched.
"""
from __future__ import annotations

import argparse
import datetime
import re
import sys
from pathlib import Path


def die(message: str) -> None:
    print(f"stamp-version: {message}", file=sys.stderr)
    raise SystemExit(1)


def parse_date(text: str) -> datetime.date:
    if not re.fullmatch(r"\d{4}-\d{2}-\d{2}", text):
        die(f"date must be YYYY-MM-DD, got {text!r}")
    try:
        return datetime.date(int(text[:4]), int(text[5:7]), int(text[8:10]))
    except ValueError:
        die(f"not a calendar date: {text!r}")


def parse_counter(text: str) -> int:
    if not re.fullmatch(r"(0|[1-9][0-9]*)", text):
        die(f"counter must be a nonnegative decimal integer, got {text!r}")
    return int(text)


def read_text(path: Path) -> str:
    try:
        return path.read_bytes().decode("utf-8")
    except FileNotFoundError:
        die(f"missing file: {path}")
    except UnicodeDecodeError:
        die(f"not UTF-8 text: {path}")


def main() -> None:
    parser = argparse.ArgumentParser(
        description="Stamp VERSION and packaging/dmt.spec as YY.MM.DD.minor.",
    )
    parser.add_argument("date", help="UTC day, YYYY-MM-DD")
    parser.add_argument("counter", help="zero-based merge ordinal for that day")
    parser.add_argument(
        "repo",
        nargs="?",
        default=None,
        help="repo root (default: repo containing this script)",
    )
    args = parser.parse_args()

    day = parse_date(args.date)
    counter = parse_counter(args.counter)
    new_version = f"{day.year % 100:02d}.{day.month:02d}.{day.day:02d}.{counter}"

    repo = Path(args.repo) if args.repo else Path(__file__).resolve().parent.parent
    version_path = repo / "VERSION"
    spec_path = repo / "packaging/dmt.spec"

    current = read_text(version_path).strip()
    if not re.fullmatch(r"\S+", current):
        die(f"VERSION must contain exactly one version: {current!r}")

    spec_lines = read_text(spec_path).splitlines(keepends=True)
    version_re = re.compile(r"^(Version:[ \t]+)(\S+)([ \t]*)$")
    matches = []
    for index, line in enumerate(spec_lines):
        body = line.rstrip("\r\n")
        match = version_re.match(body)
        if match:
            matches.append((index, line, match))
    if len(matches) != 1:
        die(f"expected exactly one Version line in {spec_path}, found {len(matches)}")
    index, line, match = matches[0]
    if match.group(2) != current:
        die(f"VERSION ({current}) and spec Version ({match.group(2)}) disagree")

    ending = line[len(line.rstrip("\r\n")):]
    spec_lines[index] = f"{match.group(1)}{new_version}{match.group(3)}{ending}"

    version_path.write_bytes(f"{new_version}\n".encode("utf-8"))
    spec_path.write_bytes("".join(spec_lines).encode("utf-8"))
    print(new_version)


if __name__ == "__main__":
    main()
