#!/usr/bin/env bash
# Keeps the packages of a CI build in a draft release of this repository, one per kind and
# branch ("CI build: appimage, master", tag name ci-appimage-master). A draft is seen only by people
# with write access, it never makes a tag, and release files do not use the Actions artifact
# storage allowance. Each build replaces the draft before it. Needs GH_TOKEN with contents: write.
#   packaging/ci-draft.sh <kind> <folder or file>...
set -euo pipefail
kind="$1"; shift
branch="${GITHUB_REF_NAME//\//-}"
tag="ci-$kind-$branch"

files=()
for arg in "$@"; do
  if [ -d "$arg" ]; then
    for f in "$arg"/*; do [ -f "$f" ] && files+=("$f"); done
  elif [ -f "$arg" ]; then
    files+=("$arg")
  fi
done
if [ ${#files[@]} -eq 0 ]; then echo "::error::no package to keep in $*"; exit 1; fi

drafts() {  # ids of the drafts of this tag name, newest first; published releases are never touched
  gh api "repos/$GITHUB_REPOSITORY/releases?per_page=100" \
    --jq "[.[] | select(.draft and .tag_name == \"$tag\")] | sort_by(.created_at) | reverse | .[].id"
}
old=$(drafts)
gh release create "$tag" --draft --target "$GITHUB_SHA" --title "CI build: $kind, $GITHUB_REF_NAME" \
  --notes "Built from $GITHUB_SHA on $(date -u +%F) by run $GITHUB_RUN_ID. A draft for trying the build; the next build on $GITHUB_REF_NAME replaces it, and it is never published." \
  "${files[@]}"
for id in $old; do gh api -X DELETE "repos/$GITHUB_REPOSITORY/releases/$id"; done
printf 'Kept in the draft release %s:\n' "$tag"; printf '  %s\n' "${files[@]##*/}"
