#!/usr/bin/env bash
# Keep every GitHub release archive-friendly and its notes up to date.
#
# For each release (or only $ONLY_TAG):
#   1. Every ROM attached under a plain name (HoneyTilt.gbc, Prism-Sudoku-v3.pocket) gets a copy named
#      with the release's tag (HoneyTilt-v1.0.0.gbc, Prism-Sudoku-v3.2.pocket). The plain name stays, so
#      `releases/latest/download/<plain name>` links and the Pages workflow keep working.
#   2. If release-notes/<tag>.md exists, its first line ("# Title") becomes the release title and the rest
#      becomes the release notes.
#
# Runs from .github/workflows/release-files.yml with GH_TOKEN and GITHUB_REPOSITORY set.
set -euo pipefail

repo="${GITHUB_REPOSITORY:?}"
if [ -n "${ONLY_TAG:-}" ]; then
  tags="$ONLY_TAG"
else
  tags="$(gh release list --repo "$repo" --limit 200 --exclude-drafts --json tagName --jq '.[].tagName')"
fi
work="$(mktemp -d)"

for tag in $tags; do
  assets="$(gh release view "$tag" --repo "$repo" --json assets --jq '.assets[].name')"
  while IFS= read -r name; do
    case "$name" in *.gbc|*.pocket) ;; *) continue ;; esac
    ext="${name##*.}"
    base="${name%.*}"
    case "$base" in *-"$tag") continue ;; esac                  # already named for this release
    stem="$(sed -E 's/-v[0-9]+(\.[0-9]+)*$//' <<<"$base")"     # Prism-Sudoku-v3 -> Prism-Sudoku
    versioned="$stem-$tag.$ext"
    if grep -qxF "$versioned" <<<"$assets"; then continue; fi
    mkdir -p "$work/$tag"
    gh release download "$tag" --repo "$repo" --pattern "$name" --dir "$work/$tag" --clobber
    cp "$work/$tag/$name" "$work/$tag/$versioned"
    gh release upload "$tag" --repo "$repo" "$work/$tag/$versioned"
    echo "$tag: attached $versioned"
  done <<<"$assets"

  notes="release-notes/$tag.md"
  if [ -f "$notes" ]; then
    title="$(head -n 1 "$notes" | sed -E 's/^#[[:space:]]*//')"
    tail -n +2 "$notes" > "$work/body.md"
    current="$(gh release view "$tag" --repo "$repo" --json name,body --jq '.name + "\n" + .body')"
    wanted="$(printf '%s\n%s' "$title" "$(cat "$work/body.md")")"
    if [ "$(printf '%s' "$current" | tr -d '\r' | sed -e 's/[[:space:]]*$//')" != "$(printf '%s' "$wanted" | sed -e 's/[[:space:]]*$//')" ]; then
      gh release edit "$tag" --repo "$repo" --title "$title" --notes-file "$work/body.md" >/dev/null
      echo "$tag: release notes updated from $notes"
    fi
  fi
done
