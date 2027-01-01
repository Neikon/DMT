#!/usr/bin/env python3
"""Assert-based tests for ci/merge-ordinal.py, using a real local git repo."""
from __future__ import annotations

import json
import subprocess
import sys
import tempfile
from pathlib import Path

SCRIPT = Path(__file__).resolve().parent / "merge-ordinal.py"
DAY1 = "2027-01-01T10:00:00Z"
DAY2 = "2027-01-02T09:00:00Z"


def git(repo: Path, *args: str) -> str:
    result = subprocess.run(
        ["git", "-C", str(repo), *args], capture_output=True, text=True
    )
    assert result.returncode == 0, (args, result.stderr)
    return result.stdout.strip()


def commit_file(repo: Path, name: str, content: str, message: str) -> str:
    path = repo / name
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(content, encoding="utf-8")
    git(repo, "add", name)
    git(repo, "commit", "-q", "-m", message)
    return git(repo, "rev-parse", "HEAD")


def merge_branch(repo: Path, branch: str, message: str) -> str:
    git(repo, "checkout", "-q", "main")
    git(repo, "merge", "-q", "--no-ff", "-m", message, branch)
    return git(repo, "rev-parse", "HEAD")


def make_history(repo: Path) -> dict[str, str]:
    git(repo, "init", "-q", "-b", "main")
    git(repo, "config", "user.name", "Test")
    git(repo, "config", "user.email", "test@example.invalid")
    commit_file(repo, "src.txt", "base\n", "initial")
    shas = {}

    def pr_merge(key: str, branch: str, name: str, content: str) -> None:
        git(repo, "checkout", "-q", "-b", branch)
        commit_file(repo, name, content, f"{key} work")
        shas[key] = merge_branch(repo, branch, f"Merge PR {key}")
        git(repo, "branch", "-q", "-D", branch)

    pr_merge("m1", "feat1", "src.txt", "feat1\n")
    pr_merge("m2", "feat2", "src2.txt", "feat2\n")
    pr_merge("docs", "docs", "docs/guía.md", "docs\n")
    pr_merge("web", "web", "flatpak/prepare-pages.py", "web\n")
    git(repo, "checkout", "-q", "-b", "shots")
    commit_file(repo, "docs/screenshots/shot.png", "shot\n", "shots work")
    shas["shots"] = merge_branch(repo, "shots", "Merge PR shots")
    git(repo, "branch", "-q", "-D", "shots")
    commit_file(repo, "src.txt", "direct\n", "direct push")
    shas["direct"] = git(repo, "rev-parse", "HEAD")
    pr_merge("next", "feat3", "src3.txt", "next day\n")
    pr_merge("later", "feat4", "src4.txt", "later\n")
    return shas


def pr(sha: str | None, merged_at: str | None, number: int, base: str = "DMT-main"):
    return {
        "number": number,
        "state": "closed",
        "merged": merged_at is not None,
        "merge_commit_sha": sha,
        "merged_at": merged_at,
        "base": {"ref": base},
    }


def run_ordinal(repo: Path, sha: str, merged_at: str, pages: list[list[dict]]) -> subprocess.CompletedProcess[str]:
    return subprocess.run(
        [sys.executable, str(SCRIPT), "ordinal", "--sha", sha, "--merged-at", merged_at,
         "--repo", str(repo)],
        input=json.dumps(pages), capture_output=True, text=True,
    )


def ordinal(repo: Path, sha: str, merged_at: str, pages: list[list[dict]]) -> int:
    result = run_ordinal(repo, sha, merged_at, pages)
    assert result.returncode == 0, result.stderr
    lines = dict(line.split("=", 1) for line in result.stdout.splitlines())
    assert lines["date"] == merged_at[:10]
    return int(lines["ordinal"])


def run_classify(repo: Path, sha: str) -> dict[str, str]:
    result = subprocess.run(
        [sys.executable, str(SCRIPT), "classify", sha, "--repo", str(repo)],
        capture_output=True, text=True,
    )
    assert result.returncode == 0, result.stderr
    return dict(line.split("=", 1) for line in result.stdout.splitlines())


def test_ordinal_and_classify():
    with tempfile.TemporaryDirectory() as tmp:
        repo = Path(tmp) / "repo"
        repo.mkdir()
        shas = make_history(repo)
        pages = [
            [pr(shas["m1"], DAY1, 1), pr(shas["m2"], DAY1, 2), pr(shas["docs"], DAY1, 3)],
            # Duplicate m1 in a second page: unique by SHA, still counts once.
            [pr(shas["m1"], DAY1, 1), pr(shas["web"], DAY1, 4),
             pr(None, None, 5),  # closed, unmerged
             pr(shas["next"], DAY2, 6), pr(shas["later"], DAY2, 7)],
        ]

        assert ordinal(repo, shas["m1"], DAY1, pages) == 0
        assert ordinal(repo, shas["m2"], DAY1, pages) == 1
        # Next-day reset: day-1 merges, docs/web-only and the direct push
        # (no PR entry) do not count.
        assert ordinal(repo, shas["next"], DAY2, pages) == 0
        # The later same-day merge is after the target in first-parent order.
        assert ordinal(repo, shas["later"], DAY2, pages) == 1

        assert run_classify(repo, shas["m1"]) == {"needs_build": "true", "web_only": "false"}
        assert run_classify(repo, shas["docs"]) == {"needs_build": "false", "web_only": "false"}
        assert run_classify(repo, shas["web"]) == {"needs_build": "false", "web_only": "true"}
        assert run_classify(repo, shas["shots"]) == {"needs_build": "false", "web_only": "true"}

        # Non-package-worthy targets have no ordinal.
        assert run_ordinal(repo, shas["docs"], DAY1, pages).returncode != 0
        assert run_ordinal(repo, shas["web"], DAY1, pages).returncode != 0
        # A direct push is not in the PR list.
        assert run_ordinal(repo, shas["direct"], DAY1, pages).returncode != 0

        git(repo, "mv", "src.txt", "archived.md")
        git(repo, "commit", "-qm", "Move source file to documentation")
        assert run_classify(repo, "HEAD") == {"needs_build": "true", "web_only": "false"}


def test_invalid_inputs():
    with tempfile.TemporaryDirectory() as tmp:
        repo = Path(tmp) / "repo"
        repo.mkdir()
        shas = make_history(repo)
        pages = [[pr(shas["m1"], DAY1, 1)]]

        # Target missing from the PR list.
        assert run_ordinal(repo, shas["m2"], DAY1, pages).returncode != 0
        # Caller merged_at disagrees with the PR list on the UTC day.
        assert run_ordinal(repo, shas["m1"], DAY2, pages).returncode != 0
        # Malformed / naive timestamps and SHAs.
        assert run_ordinal(repo, shas["m1"], "not-a-date", pages).returncode != 0
        assert run_ordinal(repo, shas["m1"], "2027-01-01T10:00:00", pages).returncode != 0
        assert run_ordinal(repo, "abc", DAY1, pages).returncode != 0
        # Unknown commit.
        assert run_ordinal(repo, "0" * 40, DAY1, [[pr("0" * 40, DAY1, 9)]]).returncode != 0
        # Malformed PR JSON and non-page structure.
        bad = subprocess.run(
            [sys.executable, str(SCRIPT), "ordinal", "--sha", shas["m1"],
             "--merged-at", DAY1, "--repo", str(repo)],
            input="{not json", capture_output=True, text=True,
        )
        assert bad.returncode != 0
        bad = subprocess.run(
            [sys.executable, str(SCRIPT), "ordinal", "--sha", shas["m1"],
             "--merged-at", DAY1, "--repo", str(repo)],
            input=json.dumps([pr(shas["m1"], DAY1, 1)]), capture_output=True, text=True,
        )
        assert bad.returncode != 0


if __name__ == "__main__":
    test_ordinal_and_classify()
    test_invalid_inputs()
    print("All merge-ordinal tests passed.")
