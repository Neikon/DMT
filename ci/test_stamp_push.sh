#!/usr/bin/env bash
# Exercise ci/stamp-push.sh against a local bare remote: newer job first,
# docs/direct commits preserved, retry/resume reuse, conflicting tag.
set -euo pipefail
ROOT=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
SCRIPT="$ROOT/ci/stamp-push.sh"
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT
export GIT_AUTHOR_NAME=Test GIT_AUTHOR_EMAIL=test@example.invalid
export GIT_COMMITTER_NAME=Test GIT_COMMITTER_EMAIL=test@example.invalid
export GIT_AUTHOR_DATE='2027-01-01T09:00:00Z' GIT_COMMITTER_DATE='2027-01-01T09:00:00Z'

g() { git -C "$1" "${@:2}"; }
bare_sha() { git --git-dir="$TMP/remote.git" rev-parse --verify --quiet "$1^{commit}" || true; }
bare_tip() { bare_sha "refs/heads/DMT-main"; }

seed() {
    local repo=$1
    mkdir -p "$repo/packaging"
    printf '0.1.0\n' > "$repo/VERSION"
    printf 'Name:           dmt\nVersion:        0.1.0\n' > "$repo/packaging/dmt.spec"
    g "$repo" init -q -b DMT-main
    g "$repo" add VERSION packaging/dmt.spec
    g "$repo" commit -q -m initial
}
merge_pr() {
    local repo=$1 branch=$2 file=$3 content=$4
    g "$repo" checkout -q -b "$branch"
    printf '%s\n' "$content" > "$repo/$file"
    g "$repo" add "$file"
    g "$repo" commit -q -m "$branch work"
    g "$repo" checkout -q DMT-main
    g "$repo" merge -q --no-ff -m "Merge $branch" "$branch"
    g "$repo" branch -q -D "$branch"
    g "$repo" rev-parse HEAD
}

git init -q --bare -b DMT-main "$TMP/remote.git"
seed "$TMP/seed"
g "$TMP/seed" remote add origin "$TMP/remote.git"
g "$TMP/seed" push -q origin DMT-main
M1=$(merge_pr "$TMP/seed" feat1 src.txt feat1)
M2=$(merge_pr "$TMP/seed" feat2 src2.txt feat2)
# A docs/direct commit on top of the newer merge, still on the old version.
g "$TMP/seed" checkout -q -b docs
printf 'docs\n' > "$TMP/seed/docs.md"
g "$TMP/seed" add docs.md
g "$TMP/seed" commit -q -m docs
g "$TMP/seed" checkout -q DMT-main
g "$TMP/seed" merge -q --no-ff -m 'Merge docs' docs
g "$TMP/seed" branch -q -D docs
printf 'direct\n' > "$TMP/seed/src.txt"
g "$TMP/seed" add src.txt
g "$TMP/seed" commit -q -m 'direct push'
DOCS_TIP=$(g "$TMP/seed" rev-parse HEAD)
g "$TMP/seed" push -q origin DMT-main

run_stamp() {
    local work=$1 sha=$2 merged_at=$3 date=$4 ordinal=$5 out=$6
    rm -rf "$work"
    git clone -q "$TMP/remote.git" "$work"
    ( cd "$work" && GITHUB_OUTPUT="$out" SOURCE_SHA="$sha" MERGED_AT="$merged_at" \
        DATE="$date" ORDINAL="$ordinal" STAMP_REMOTE=origin STAMP_BRANCH=DMT-main \
        STAMP_REPO="$work" bash "$SCRIPT" )
}

# Newer job first: stamp M2 (ordinal 1) onto the moved tip (docs/direct kept).
run_stamp "$TMP/w2" "$M2" '2027-01-01T11:00:00Z' 2027-01-01 1 "$TMP/out2"
SNAP2=$(grep '^versioned_sha=' "$TMP/out2" | cut -d= -f2)
[[ "$(grep '^version=' "$TMP/out2" | cut -d= -f2)" == 27.01.01.1 ]]
[[ "$(bare_sha "refs/tags/dmt-$M2")" == "$SNAP2" ]]
[[ "$(g "$TMP/w2" rev-parse --verify "${SNAP2}^")" == "$M2" ]]
[[ "$(g "$TMP/w2" diff --name-only "$M2" "$SNAP2" | LC_ALL=C sort)" == $'VERSION\npackaging/dmt.spec' ]]
[[ "$(g "$TMP/w2" log -1 --format='%an <%ae> %aI | %cn <%ce> %cI | %s' "$SNAP2")" == 'github-actions[bot] <github-actions[bot]@users.noreply.github.com> 2027-01-01T11:00:00Z | github-actions[bot] <github-actions[bot]@users.noreply.github.com> 2027-01-01T11:00:00Z | Stamp version 27.01.01.1' ]]
# Main moved past M2, so the stamp landed on the docs/direct tip, not on M2.
TIP=$(bare_tip)
[[ "$(g "$TMP/w2" rev-parse --verify "${TIP}^")" == "$DOCS_TIP" ]]
[[ "$(g "$TMP/w2" show "$TIP:VERSION")" == 27.01.01.1 ]]
git --git-dir="$TMP/remote.git" merge-base --is-ancestor "$DOCS_TIP" "$TIP"
git --git-dir="$TMP/remote.git" merge-base --is-ancestor "$M2" "$TIP"

# Older job runs second: its snapshot/tag are still published, main is not lowered.
run_stamp "$TMP/w1" "$M1" '2027-01-01T10:00:00Z' 2027-01-01 0 "$TMP/out1"
SNAP1=$(grep '^versioned_sha=' "$TMP/out1" | cut -d= -f2)
[[ "$(grep '^version=' "$TMP/out1" | cut -d= -f2)" == 27.01.01.0 ]]
[[ "$(bare_sha "refs/tags/dmt-$M1")" == "$SNAP1" ]]
[[ "$(bare_tip)" == "$TIP" ]]
[[ "$(g "$TMP/w1" show "$(bare_tip):VERSION")" == 27.01.01.1 ]]

# Resume/retry: re-running the newer stamp reuses the identical tag and main.
run_stamp "$TMP/w2b" "$M2" '2027-01-01T11:00:00Z' 2027-01-01 1 "$TMP/out2b"
[[ "$(grep '^versioned_sha=' "$TMP/out2b" | cut -d= -f2)" == "$SNAP2" ]]
[[ "$(bare_tip)" == "$TIP" ]]

# A conflicting pre-existing tag is never force-pushed over (fresh fixture).
git init -q --bare -b DMT-main "$TMP/remote2.git"
seed "$TMP/seed2"
g "$TMP/seed2" remote add origin "$TMP/remote2.git"
g "$TMP/seed2" push -q origin DMT-main
INITIAL=$(g "$TMP/seed2" rev-parse HEAD)
M3=$(merge_pr "$TMP/seed2" feat3 src3.txt feat3)
g "$TMP/seed2" push -q origin DMT-main
g "$TMP/seed2" tag "dmt-$M3" "$INITIAL"
g "$TMP/seed2" push -q origin "refs/tags/dmt-$M3"
if ( rm -rf "$TMP/wbad" && git clone -q "$TMP/remote2.git" "$TMP/wbad" \
    && cd "$TMP/wbad" && GITHUB_OUTPUT="$TMP/outbad" SOURCE_SHA="$M3" \
       MERGED_AT='2027-01-01T12:00:00Z' DATE=2027-01-01 ORDINAL=0 \
       STAMP_REMOTE=origin STAMP_BRANCH=DMT-main STAMP_REPO="$TMP/wbad" \
       bash "$SCRIPT" ) 2>/dev/null; then
    echo "Conflicting tag was overwritten" >&2; exit 1
fi
[[ "$(git --git-dir="$TMP/remote2.git" rev-parse --verify "refs/tags/dmt-$M3^{commit}")" == "$INITIAL" ]]

echo "All stamp-push tests passed."
