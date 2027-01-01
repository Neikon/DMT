#!/usr/bin/env python3
"""Classify changed paths and compute the deterministic UTC merge ordinal.

Usage:
    merge-ordinal.py classify [--repo PATH] [SHA]
    gh api --paginate --slurp \\
        "repos/$GITHUB_REPOSITORY/pulls?state=closed&base=DMT-main&per_page=100" \\
        | merge-ordinal.py ordinal --sha SHA --merged-at TIMESTAMP [--repo PATH]

`classify` diffs SHA (default HEAD) against its first parent and prints
`needs_build` / `web_only`, exactly as the `changes` job did inline.
`ordinal` prints `date` / `ordinal` for a package-worthy merge: the count of
unique, package-worthy merged PRs on the same UTC day as --merged-at that
precede SHA in first-parent order. SHA is last, so the first such merge of
the day gets 0. Direct pushes, closed-unmerged PRs, docs/web-only merges
and merges after SHA are excluded. The caller supplies the verified merge
SHA and GitHub merged_at (UTC); this script only reads the PR JSON from
stdin and local git history, never the network.
"""
from __future__ import annotations

import argparse
import datetime
import json
import re
import subprocess
import sys
from pathlib import Path


def die(message: str) -> None:
    print(f"merge-ordinal: {message}", file=sys.stderr)
    raise SystemExit(1)


def parse_timestamp(text: str, label: str) -> datetime.datetime:
    if not isinstance(text, str) or not text.strip():
        die(f"{label} must be an ISO 8601 UTC timestamp, got {text!r}")
    try:
        parsed = datetime.datetime.fromisoformat(
            text[:-1] + "+00:00" if text.endswith(("Z", "z")) else text
        )
    except ValueError:
        die(f"{label} is not an ISO 8601 timestamp: {text!r}")
    if parsed.tzinfo is None:
        die(f"{label} must include a UTC offset: {text!r}")
    return parsed.astimezone(datetime.timezone.utc)


def parse_sha(text: str, label: str) -> str:
    if not re.fullmatch(r"[0-9a-f]{40}", text):
        die(f"{label} must be a full lowercase hex SHA, got {text!r}")
    return text


def classify_paths(paths) -> tuple[bool, bool]:
    """Return (needs_build, web_only) for paths diffed against a first parent."""
    needs_build = False
    web_only = True
    for path in paths:
        if path == "flatpak/prepare-pages.py" or path.startswith("docs/screenshots/"):
            continue
        if path.startswith("docs/") or path.endswith(".md"):
            web_only = False
        else:
            needs_build = True
            web_only = False
    return needs_build, web_only


def run_git(repo: Path, *args: str) -> subprocess.CompletedProcess[str]:
    return subprocess.run(
        ["git", "-C", str(repo), *args], capture_output=True, text=True,
        errors="surrogateescape",
    )


def classify_commit(repo: Path, sha: str, *, allow_no_parent: bool = False) -> tuple[bool, bool]:
    result = run_git(repo, "diff", "--no-renames", "--name-only", "-z", f"{sha}^1", sha)
    if result.returncode != 0:
        if allow_no_parent and run_git(repo, "rev-parse", "--verify", f"{sha}^{{commit}}").returncode == 0:
            if run_git(repo, "rev-parse", "--verify", f"{sha}^1").returncode != 0:
                return True, False
        die(f"git diff against first parent of {sha} failed: {result.stderr.strip()}")
    return classify_paths(path for path in result.stdout.split("\0") if path)


def first_parent_shas(repo: Path, target: str) -> list[str]:
    result = run_git(repo, "rev-list", "--first-parent", target)
    if result.returncode != 0:
        die(f"git rev-list --first-parent {target} failed: {result.stderr.strip()}")
    chain = result.stdout.splitlines()
    if not chain or chain[0] != target:
        die(f"{target} is not the first entry of its first-parent chain")
    return chain


def load_prs(text: str, base: str) -> dict[str, datetime.datetime]:
    try:
        data = json.loads(text)
    except json.JSONDecodeError as exc:
        die(f"invalid PR JSON: {exc}")
    if not isinstance(data, list):
        die("PR JSON must be a list of pages (gh api --paginate --slurp output)")
    prs: dict[str, datetime.datetime] = {}
    for page_index, page in enumerate(data):
        if not isinstance(page, list):
            die(f"PR JSON page {page_index} is not a list")
        for entry in page:
            if not isinstance(entry, dict):
                die(f"PR JSON page {page_index} contains a non-object entry")
            sha = entry.get("merge_commit_sha")
            merged_at = entry.get("merged_at")
            if not sha or not merged_at or entry.get("merged") is False:
                continue
            if not isinstance(sha, str) or not re.fullmatch(r"[0-9a-f]{40}", sha):
                die(f"invalid merge_commit_sha: {sha!r}")
            entry_base = entry.get("base")
            if isinstance(entry_base, dict) and entry_base.get("ref") not in (None, base):
                continue
            prs.setdefault(sha, parse_timestamp(merged_at, "merged_at"))
    return prs


def cmd_classify(args: argparse.Namespace) -> None:
    needs_build, web_only = classify_commit(args.repo, args.sha, allow_no_parent=True)
    print(f"needs_build={'true' if needs_build else 'false'}")
    print(f"web_only={'true' if web_only else 'false'}")


def cmd_ordinal(args: argparse.Namespace) -> None:
    target = parse_sha(args.sha, "--sha")
    caller_merged_at = parse_timestamp(args.merged_at, "--merged-at")
    prs = load_prs(sys.stdin.read(), args.base)
    if target not in prs:
        die(f"target SHA {target} not present in PR list; retry with a fresh PR list")
    if prs[target].date() != caller_merged_at.date():
        die(
            f"--merged-at UTC date {caller_merged_at.date()} disagrees with "
            f"PR list merged_at UTC date {prs[target].date()} for {target}"
        )
    chain = first_parent_shas(args.repo, target)
    if not classify_commit(args.repo, target)[0]:
        die(f"target SHA {target} is not package-worthy")
    ordinal = 0
    for sha in chain[1:]:
        if prs.get(sha) is None or prs[sha].date() != caller_merged_at.date():
            continue
        if classify_commit(args.repo, sha)[0]:
            ordinal += 1
    print(f"date={caller_merged_at.date().isoformat()}")
    print(f"ordinal={ordinal}")


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest="command", required=True)

    classify = sub.add_parser("classify", help="classify SHA against its first parent")
    classify.add_argument("sha", nargs="?", default="HEAD")
    classify.add_argument("--repo", type=Path, default=None)
    classify.set_defaults(func=cmd_classify)

    ordinal = sub.add_parser("ordinal", help="UTC-day ordinal for a merged PR")
    ordinal.add_argument("--sha", required=True)
    ordinal.add_argument("--merged-at", required=True)
    ordinal.add_argument("--base", default="DMT-main")
    ordinal.add_argument("--repo", type=Path, default=None)
    ordinal.set_defaults(func=cmd_ordinal)

    args = parser.parse_args()
    if args.repo is None:
        args.repo = Path(__file__).resolve().parent.parent
    args.func(args)


if __name__ == "__main__":
    main()
