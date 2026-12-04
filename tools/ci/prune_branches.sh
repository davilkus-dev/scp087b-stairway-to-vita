#!/usr/bin/env bash
# Delete remote branches that are fully merged into main and have no open pull request (owner, 2026-12-04).
# The only allowed way to delete a remote branch (AGENTS.md hard rule 2). The maintainer runs it after every merged
# block (a step or a wave). Never touches main or the current branch.
#
#   tools/ci/prune_branches.sh            list what would be deleted
#   tools/ci/prune_branches.sh --delete   delete them
#
# Needs `gh` (the checks) and git push access to origin (the deletion). Works in the owner's WSL with `gh` logged in.
set -euo pipefail
repo="${PRUNE_REPO:-davilkus-dev/scp087b-stairway-to-vita}"
delete=0
[[ ${1:-} == --delete ]] && delete=1
current="$(git -C "$(dirname -- "${BASH_SOURCE[0]}")" rev-parse --abbrev-ref HEAD 2>/dev/null || true)"

kept=0 gone=0
page=1
branches=()
while :; do
    batch="$(gh api "repos/$repo/branches?per_page=100&page=$page" --jq '.[].name')"
    [[ -z $batch ]] && break
    mapfile -t -O "${#branches[@]}" branches <<<"$batch"
    ((page++))
done

for b in "${branches[@]}"; do
    [[ $b == main || $b == "$current" ]] && { kept=$((kept + 1)); continue; }
    open="$(gh api "repos/$repo/pulls?state=open&head=${repo%%/*}:$b" --jq 'length')"
    ahead="$(gh api "repos/$repo/compare/main...$b" --jq '.ahead_by')"
    if [[ $open != 0 || $ahead != 0 ]]; then
        echo "keep    $b (open pull requests: $open, commits not in main: $ahead)"
        kept=$((kept + 1))
        continue
    fi
    if ((delete)); then
        # The cloud sessions' GitHub proxy refuses ref deletion through the REST API (HTTP 403), so delete with git.
        git -C "$(dirname -- "${BASH_SOURCE[0]}")" push -q origin --delete "$b"
        echo "deleted $b"
    else
        echo "merged  $b"
    fi
    gone=$((gone + 1))
done
echo "[OK] $( ((delete)) && echo deleted || echo deletable ): $gone, kept: $kept"
