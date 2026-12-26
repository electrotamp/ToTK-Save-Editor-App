#!/usr/bin/env bash
# The only way to publish a release. Runs every check, and publishes only with
# --publish. See docs/RELEASING.md.
#   bash scripts/release.sh NOTES.md CONSOLE.log [--publish]
set -euo pipefail
cd "$(dirname "$0")/.."
notes="${1:?release notes file}"; log="${2:?log from a console running this build}"; publish="${3:-}"
repo=electrotamp/ToTK-Save-Editor-App
nro=build-switch/totk_save_editor.nro
fail() { echo "NOT RELEASED: $*" >&2; exit 1; }
version="$(sed -nE 's/^project\(.* VERSION ([0-9.]+)\)/\1/p' CMakeLists.txt)"

python -I scripts/release_check.py --also "$notes" "$log" || fail "the release check found problems"
[[ -z "$(git status --porcelain --ignore-submodules=dirty)" ]] || fail "there are uncommitted changes"
git fetch -q origin
[[ "$(git rev-parse HEAD)" == "$(git rev-parse origin/main)" ]] || fail "this commit is not what origin/main has"
[[ -z "$(git ls-remote --tags origin "refs/tags/v$version")" ]] || fail "v$version is already published"
sha="$(sha256sum "$nro" | cut -d' ' -f1)"
echo "v$version is ready: $nro ($sha)"
[[ "$publish" == --publish ]] || { echo "Checks only. Add --publish to release it."; exit 0; }

gh release create "v$version" "$nro" -R "$repo" --target "$(git rev-parse HEAD)" \
  --title "ToTK Save Editor v$version" --notes-file "$notes"
digest="$(gh api "repos/$repo/releases/tags/v$version" --jq '.assets[] | select(.name=="totk_save_editor.nro") | .digest')"
[[ "$digest" == "sha256:$sha" ]] || fail "GitHub has a different file ($digest)"
echo "Released, and GitHub has the same file."
