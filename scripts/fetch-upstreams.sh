#!/usr/bin/env bash
# Fetch the upstream repositories at the commits pinned in UPSTREAMS.md into upstream/ (git-ignored).
#   scripts/fetch-upstreams.sh
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
DEST="$ROOT/upstream"
mkdir -p "$DEST"

# rows look like: | https://github.com/Owner/Repo | `<40 hex>` | date |
grep -E '^\| https://github.com/' "$ROOT/UPSTREAMS.md" | while IFS='|' read -r _ url sha _; do
    url="$(echo "$url" | xargs)"
    sha="$(echo "$sha" | tr -d '` ' )"
    name="$(basename "$url" | tr '[:upper:]' '[:lower:]')"
    dir="$DEST/$name"
    if [ ! -d "$dir/.git" ]; then
        git init -q "$dir"
        git -C "$dir" remote add origin "$url"
    fi
    echo "== $name @ ${sha:0:12}"
    GIT_LFS_SKIP_SMUDGE=1 git -C "$dir" fetch -q --depth 1 origin "$sha"
    GIT_LFS_SKIP_SMUDGE=1 git -C "$dir" checkout -q --detach FETCH_HEAD
done
