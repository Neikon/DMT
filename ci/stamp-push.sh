#!/usr/bin/env bash
# Stamp VERSION and packaging/dmt.spec on a merged commit and publish the
# versioned snapshot. The caller (workflow) computes DATE/ORDINAL from the
# merged PR's merged_at via ci/merge-ordinal.py; this script only does git
# work and never touches the network beyond the configured remote.
#
# Env: SOURCE_SHA, MERGED_AT, DATE, ORDINAL (required)
#      STAMP_REMOTE (default origin), STAMP_BRANCH (default DMT-main)
#      STAMP_REPO (default .)  STAMP_AUTHOR_NAME/EMAIL (default github-actions[bot])
# Writes versioned_sha/version to $GITHUB_OUTPUT when set.
set -euo pipefail

: "${SOURCE_SHA:?SOURCE_SHA is required}"
: "${MERGED_AT:?MERGED_AT is required}"
: "${DATE:?DATE is required}"
: "${ORDINAL:?ORDINAL is required}"

REMOTE=${STAMP_REMOTE:-origin}
BRANCH=${STAMP_BRANCH:-DMT-main}
REPO=${STAMP_REPO:-.}
AUTHOR_NAME=${STAMP_AUTHOR_NAME:-github-actions[bot]}
AUTHOR_EMAIL=${STAMP_AUTHOR_EMAIL:-github-actions[bot]@users.noreply.github.com}
TAG="dmt-$SOURCE_SHA"

[[ "$SOURCE_SHA" =~ ^[0-9a-f]{40}$ ]] || {
    echo "SOURCE_SHA must be a full lowercase hex SHA: $SOURCE_SHA" >&2; exit 1; }
[[ "$MERGED_AT" == *Z || "$MERGED_AT" == *+00:00 || "$MERGED_AT" == *-00:00 ]] || {
    echo "MERGED_AT must be a UTC timestamp: $MERGED_AT" >&2; exit 1; }

SCRIPT_DIR=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
stamp_script=$(mktemp)
trap 'rm -f -- "$stamp_script"' EXIT
cp -- "$SCRIPT_DIR/stamp-version.py" "$stamp_script"
cd -- "$REPO"

git rev-parse --verify --quiet "$SOURCE_SHA^{commit}" >/dev/null || {
    echo "Source commit $SOURCE_SHA not present" >&2; exit 1; }

version_cmp() {
    # Prints -1, 0 or 1 comparing numeric dotted versions (padded with zeros).
    local a=$1 b=$2
    [[ "$a" =~ ^[0-9]+(\.[0-9]+)*$ ]] || { echo "invalid version: $a" >&2; return 2; }
    [[ "$b" =~ ^[0-9]+(\.[0-9]+)*$ ]] || { echo "invalid version: $b" >&2; return 2; }
    local IFS='.'
    local -a av=($a) bv=($b) i
    local n=${#av[@]}
    (( ${#bv[@]} > n )) && n=${#bv[@]}
    for (( i = 0; i < n; i++ )); do
        local x=${av[i]:-0} y=${bv[i]:-0}
        (( 10#$x > 10#$y )) && { printf '1\n'; return 0; }
        (( 10#$x < 10#$y )) && { printf -- '-1\n'; return 0; }
    done
    printf '0\n'
}

commit_stamp() {
    # $1 = parent sha, $2 = new version. Working tree must be stamped already.
    local parent=$1 version=$2
    git add -- VERSION packaging/dmt.spec
    git diff --cached --quiet -- . ':(exclude)VERSION' ':(exclude)packaging/dmt.spec' || {
        echo "Stamp changed unexpected paths" >&2; exit 1; }
    GIT_AUTHOR_NAME="$AUTHOR_NAME" GIT_AUTHOR_EMAIL="$AUTHOR_EMAIL" \
    GIT_AUTHOR_DATE="$MERGED_AT" \
    GIT_COMMITTER_NAME="$AUTHOR_NAME" GIT_COMMITTER_EMAIL="$AUTHOR_EMAIL" \
    GIT_COMMITTER_DATE="$MERGED_AT" \
        git -c commit.gpgsign=false commit -q --allow-empty -m "Stamp version $version"
    [[ "$(git rev-parse --verify 'HEAD^')" == "$parent" ]] || {
        echo "Stamp commit parent is not $parent" >&2; exit 1; }
    git rev-parse HEAD
}

# --- Snapshot: version-only commit on top of the source merge commit ---
git switch --detach -q "$SOURCE_SHA"
git reset -q --hard HEAD
new_version=$(python3 "$stamp_script" "$DATE" "$ORDINAL" .)
snapshot_sha=$(commit_stamp "$SOURCE_SHA" "$new_version")

# --- Publish the snapshot under dmt-<source SHA> (non-force, reuse identical) ---
existing_local=$(git rev-parse --verify --quiet "refs/tags/$TAG^{commit}" || true)
if [[ -n "$existing_local" && "$existing_local" != "$snapshot_sha" ]]; then
    echo "Local tag $TAG points to $existing_local, not $snapshot_sha" >&2; exit 1
fi
git update-ref "refs/tags/$TAG" "$snapshot_sha"
if ! git push "$REMOTE" "refs/tags/$TAG:refs/tags/$TAG"; then
    if ! git fetch --no-tags "$REMOTE" "+refs/tags/$TAG:refs/tags/$TAG"; then
        echo "Tag $TAG push failed and remote tag could not be fetched" >&2; exit 1
    fi
    remote_tag=$(git rev-parse --verify "refs/tags/$TAG^{commit}")
    [[ "$remote_tag" == "$snapshot_sha" ]] || {
        echo "Remote tag $TAG points to $remote_tag, not $snapshot_sha; refusing to force" >&2; exit 1; }
    echo "Tag $TAG already exists with the identical snapshot; reusing it."
fi

# --- Update DMT-main with a non-force fast-forward, bounded retry ---
published=false
for attempt in 1 2 3; do
    git fetch --no-tags "$REMOTE" "+refs/heads/$BRANCH:refs/remotes/$REMOTE/$BRANCH"
    tip=$(git rev-parse --verify "refs/remotes/$REMOTE/$BRANCH^{commit}")
    if [[ "$tip" == "$snapshot_sha" ]]; then
        published=true; break
    fi
    if [[ "$tip" == "$SOURCE_SHA" ]]; then
        if git push "$REMOTE" "$snapshot_sha:refs/heads/$BRANCH"; then
            published=true; break
        fi
        echo "Branch push attempt $attempt rejected; retrying with fresh tip."
        continue
    fi
    git merge-base --is-ancestor "$SOURCE_SHA" "$tip" || {
        echo "Remote $BRANCH tip $tip does not descend from source $SOURCE_SHA" >&2; exit 1; }
    tip_version=$(git show "$tip:VERSION" | tr -d '[:space:]')
    tip_spec_version=$(git show "$tip:packaging/dmt.spec" | awk '$1 == "Version:" {print $2; exit}')
    [[ -n "$tip_version" && "$tip_version" == "$tip_spec_version" ]] || {
        echo "Remote tip $tip has mismatched VERSION ($tip_version) and spec Version ($tip_spec_version)" >&2; exit 1; }
    comparison=$(version_cmp "$tip_version" "$new_version")
    if [[ "$comparison" != -1 ]]; then
        echo "Remote $BRANCH already at $tip_version (>= $new_version); leaving it."
        published=true; break
    fi
    git switch --detach -q "$tip"
    git reset -q --hard HEAD
    stamped=$(python3 "$stamp_script" "$DATE" "$ORDINAL" .)
    [[ "$stamped" == "$new_version" ]] || {
        echo "Stamping tip produced $stamped, expected $new_version" >&2; exit 1; }
    new_tip=$(commit_stamp "$tip" "$new_version")
    if git push "$REMOTE" "$new_tip:refs/heads/$BRANCH"; then
        published=true; break
    fi
    echo "Branch push attempt $attempt rejected; retrying with fresh tip."
done
[[ "$published" == true ]] || {
    echo "Failed to update $BRANCH after 3 attempts" >&2; exit 1; }

echo "Stamped $SOURCE_SHA as $new_version (snapshot $snapshot_sha)"
if [[ -n "${GITHUB_OUTPUT:-}" ]]; then
    {
        printf 'versioned_sha=%s\n' "$snapshot_sha"
        printf 'version=%s\n' "$new_version"
    } >> "$GITHUB_OUTPUT"
fi
