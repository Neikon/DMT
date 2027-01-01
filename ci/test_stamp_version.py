#!/usr/bin/env python3
"""Assert-based tests for ci/stamp-version.py, using temp checkouts only."""
from __future__ import annotations

import subprocess
import sys
import tempfile
from pathlib import Path

SCRIPT = Path(__file__).resolve().parent / "stamp-version.py"


def make_repo(root: Path, version="0.1.0", spec_version="0.1.0", extra_version_line=False):
    (root / "packaging").mkdir(parents=True, exist_ok=True)
    if version is not None:
        (root / "VERSION").write_text(f"{version}\n", encoding="utf-8")
    spec = "# Keep Version in sync with VERSION.\n"
    spec += "Name:           dmt\n"
    if spec_version is not None:
        spec += f"Version:        {spec_version}\n"
    if extra_version_line:
        spec += "Version:        0.1.0\n"
    spec += "Release:        1%{?dist}\nSummary:        keep me\n%description\nother line\n"
    (root / "packaging/dmt.spec").write_text(spec, encoding="utf-8")
    return root


def run_stamp(repo: Path, date: str, counter: str):
    return subprocess.run(
        [sys.executable, str(SCRIPT), date, counter, str(repo)],
        capture_output=True, text=True,
    )


def read_version(repo: Path) -> str:
    return (repo / "VERSION").read_text(encoding="utf-8").strip()


def spec_version_line(repo: Path) -> str:
    for line in (repo / "packaging/dmt.spec").read_text(encoding="utf-8").splitlines():
        if line.startswith("Version:"):
            return line
    raise AssertionError("no Version line in spec")


def snapshot(repo: Path):
    files = [repo / "VERSION", repo / "packaging/dmt.spec"]
    return {p: (p.read_bytes() if p.exists() else None) for p in files}


def test_dec_to_jan_and_same_day():
    with tempfile.TemporaryDirectory() as tmp:
        repo = make_repo(Path(tmp))
        result = run_stamp(repo, "2026-12-31", "0")
        assert result.returncode == 0, result.stderr
        assert read_version(repo) == "26.12.31.0"
        assert spec_version_line(repo) == "Version:        26.12.31.0"

        result = run_stamp(repo, "2027-01-01", "0")
        assert result.returncode == 0, result.stderr
        assert read_version(repo) == "27.01.01.0"
        assert spec_version_line(repo) == "Version:        27.01.01.0"
        spec = (repo / "packaging/dmt.spec").read_text(encoding="utf-8")
        assert spec.count("\nVersion:") == 1
        assert "Summary:        keep me" in spec
        assert "%description\nother line\n" in spec

    with tempfile.TemporaryDirectory() as tmp:
        repo = make_repo(Path(tmp))
        assert run_stamp(repo, "2024-02-29", "0").returncode == 0
        assert read_version(repo) == "24.02.29.0"
        assert run_stamp(repo, "2024-02-29", "1").returncode == 0
        assert read_version(repo) == "24.02.29.1"
        assert spec_version_line(repo) == "Version:        24.02.29.1"


def test_rerun_same_inputs():
    with tempfile.TemporaryDirectory() as tmp:
        repo = make_repo(Path(tmp))
        assert run_stamp(repo, "2026-12-31", "0").returncode == 0
        after_first = snapshot(repo)
        result = run_stamp(repo, "2026-12-31", "0")
        assert result.returncode == 0, result.stderr
        assert snapshot(repo) == after_first
        assert read_version(repo) == "26.12.31.0"


def test_invalid_inputs_keep_files_untouched():
    bad = [
        ("2026-02-30", "0"), ("2026-13-01", "0"), ("2026-2-03", "0"),
        ("2026/12/31", "0"), ("2026-12-31", "-1"), ("2026-12-31", "+1"),
        ("2026-12-31", "01"), ("2026-12-31", "1.0"), ("2026-12-31", "abc"),
        ("2026-12-31", ""), ("2026-12-31", " 1"),
    ]
    for date, counter in bad:
        with tempfile.TemporaryDirectory() as tmp:
            repo = make_repo(Path(tmp))
            before = snapshot(repo)
            result = run_stamp(repo, date, counter)
            assert result.returncode != 0, (date, counter, result)
            assert snapshot(repo) == before, (date, counter)

    variants = [
        dict(version="0.1.0", spec_version="0.1.1"),          # mismatched
        dict(version="0.1.0", spec_version=None),             # missing Version
        dict(version="0.1.0", spec_version="0.1.0", extra_version_line=True),
        dict(version=None),                                    # missing VERSION
    ]
    for kwargs in variants:
        with tempfile.TemporaryDirectory() as tmp:
            repo = make_repo(Path(tmp), **kwargs)
            before = snapshot(repo)
            result = run_stamp(repo, "2026-12-31", "0")
            assert result.returncode != 0, (kwargs, result)
            assert snapshot(repo) == before, kwargs

    with tempfile.TemporaryDirectory() as tmp:
        repo = make_repo(Path(tmp))
        (repo / "packaging/dmt.spec").unlink()
        before = snapshot(repo)
        assert run_stamp(repo, "2026-12-31", "0").returncode != 0
        assert snapshot(repo) == before


if __name__ == "__main__":
    test_dec_to_jan_and_same_day()
    test_rerun_same_inputs()
    test_invalid_inputs_keep_files_untouched()
    print("All stamp-version tests passed.")
