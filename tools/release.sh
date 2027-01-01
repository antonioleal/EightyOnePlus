#!/bin/bash
#
# tools/release.sh - start a release of EightyOne+ on GitHub.
#
# Usage: tools/release.sh [--test] [--watch] [--dry-run]
#        tools/release.sh --retry [TAG] [--watch]
#        tools/release.sh --delete TAG
#
#   (none)       tag the current commit v<version> (the version in
#                CMakeLists.txt) and push the tag: GitHub's CI builds and
#                tests everything, and its release job makes a DRAFT
#                release with the AppImage, the disk image, the Windows zips
#                and MSIs and SHA256SUMS, its text from
#                packages/release-notes.md.  I publish the draft myself, on
#                GitHub (Releases > the draft > Edit > Publish release).
#   --test       the tag is v<version>-test<date>: a draft pre-release, to
#                try the release job out (remove it with --delete)
#   --watch      follow the tag's CI run to its end, then show the draft
#   --dry-run    only the checks: no tag, no push
#   --retry      rerun the failed jobs of the tag's run (e.g. macos-15 that
#                got no runner); the release job then runs again.  TAG:
#                default v<version>
#   --delete TAG remove TAG's release (draft or published) and the tag, on
#                GitHub and here, to start again
#   -h, --help   show this help
#
# Checks first: gh logged in, the tree clean, on main and equal to
# origin/main (the commit is on GitHub), the tag and its release not there
# yet, packages/release-notes.md naming the version, and the last CI run
# of main green for this commit (or for an earlier one, when only
# documentation or this script changed since).  Then it asks before tagging.

set -euo pipefail

SELF=$(readlink -f "$0" 2>/dev/null || echo "$0")
SELF="$(cd "$(dirname "$SELF")" && pwd)/$(basename "$SELF")"
cd "$(dirname "$SELF")/.."

WORKFLOW=build.yml
TEST=0 WATCH=0 DRY=0 MODE=release TAG=

usage() { sed -n '3,30p' "$SELF" | sed 's/^# \{0,1\}//'; }
die() { echo "release.sh: $*" >&2; exit 1; }

while [ $# -gt 0 ]; do
        case "$1" in
        --test)    TEST=1 ;;
        --watch)   WATCH=1 ;;
        --dry-run) DRY=1 ;;
        --retry)   MODE=retry
                   if [ $# -gt 1 ] && [ "${2#-}" = "$2" ]; then TAG=$2; shift; fi ;;
        --delete)  MODE=delete; TAG=${2:?--delete needs a tag}; shift ;;
        -h|--help) usage; exit 0 ;;
        *)         echo "Unknown option: $1" >&2; usage >&2; exit 2 ;;
        esac
        shift
done

command -v gh >/dev/null || die "needs the GitHub CLI, gh"
gh auth status >/dev/null 2>&1 || die "gh is not logged in (gh auth login)"

VERSION=$(sed -n 's/^project(EightyOne VERSION \([0-9.]*\).*/\1/p' CMakeLists.txt)
[ -n "$VERSION" ] || die "no version found in CMakeLists.txt"

confirm() {
        local answer
        read -r -p "$1 [y/N] " answer
        [ "$answer" = y ] || [ "$answer" = Y ] || { echo "Nothing done."; exit 1; }
}

# The newest run of the workflow for a tag's push.
tag_run() {
        gh run list -w "$WORKFLOW" -b "$1" -e push -L 1 --json databaseId -q '.[0].databaseId'
}

# Follows a run, then shows the draft (or says which job failed).
watch_run() {
        local tag=$1 run=
        echo "==> Waiting for the CI run of $tag"
        for _ in $(seq 30); do
                run=$(tag_run "$tag")
                [ -n "$run" ] && break
                sleep 10
        done
        [ -n "$run" ] || die "no CI run started for $tag (see the Actions tab)"
        gh run watch "$run" --interval 60 >/dev/null || true
        show_result "$tag" "$run"
}

show_result() {
        local tag=$1 run=$2
        if gh release view "$tag" >/dev/null 2>&1; then
                echo "==> Draft release ready: $(gh release view "$tag" --json url -q .url)"
                gh release view "$tag" --json assets \
                        -q '.assets[] | "    \(.name)  " + (if .size < 1048576 then "\(.size / 1024 | ceil) KB"
                                                    else "\(.size / 1048576 * 10 | floor / 10) MB" end)'
                echo "    Check it, then publish it on GitHub (Edit > Publish release)."
        else
                echo "==> No release made.  Jobs that did not pass in run $run:"
                gh run view "$run" --json jobs \
                        -q '.jobs[] | select(.conclusion != "success" and .conclusion != "skipped") | "    \(.name): \(.conclusion)"'
                echo "    $(gh run view "$run" --json url -q .url)"
                echo "    A job that got no runner: tools/release.sh --retry $tag"
        fi
}

if [ "$MODE" = delete ]; then
        if gh release view "$TAG" >/dev/null 2>&1; then
                gh release view "$TAG" --json isDraft,url -q '"    release: \(.url) (draft: \(.isDraft))"'
        fi
        confirm "Delete the release $TAG (if any) and the tag $TAG on GitHub and here?"
        gh release delete "$TAG" --yes --cleanup-tag 2>/dev/null && echo "==> Release and tag on GitHub removed" ||
                { git push -q origin --delete "$TAG" 2>/dev/null && echo "==> Tag on GitHub removed" || true; }
        git tag -d "$TAG" >/dev/null 2>&1 && echo "==> Tag here removed" || true
        exit 0
fi

if [ "$MODE" = retry ]; then
        TAG=${TAG:-v$VERSION}
        run=$(tag_run "$TAG")
        [ -n "$run" ] || die "no CI run found for $TAG"
        confirm "Rerun the failed jobs of run $run ($TAG)?"
        gh run rerun "$run" --failed
        if [ "$WATCH" = 1 ]; then sleep 15; watch_run "$TAG"; fi
        exit 0
fi

# A release: the checks.
echo "==> Checking"
[ -z "$(git status --porcelain)" ] || die "the tree has changes: commit them first"
[ "$(git rev-parse --abbrev-ref HEAD)" = main ] || die "not on main"
git fetch -q origin
HEAD_SHA=$(git rev-parse HEAD)
[ "$HEAD_SHA" = "$(git rev-parse origin/main)" ] ||
        die "main is not origin/main: push first (or pull)"

if [ "$TEST" = 1 ]; then TAG=v$VERSION-test$(date +%Y%m%d%H%M); else TAG=v$VERSION; fi
git rev-parse -q --verify "refs/tags/$TAG" >/dev/null && die "the tag $TAG is already here (--delete $TAG)"
[ -z "$(git ls-remote --tags origin "refs/tags/$TAG")" ] || die "the tag $TAG is already on GitHub (--delete $TAG)"
gh release view "$TAG" >/dev/null 2>&1 && die "a release $TAG already exists (--delete $TAG)"
grep -q "$VERSION" packages/release-notes.md || die "packages/release-notes.md does not name $VERSION"

# The last run of main: for this commit, or for an earlier one when only
# files the workflow ignores (Markdown, the packages' READMEs, this script)
# changed since.
read -r RUN RUN_SHA RUN_STATUS < <(gh run list -w "$WORKFLOW" -b main -e push -L 1 \
        --json databaseId,headSha,status -q '.[0] | "\(.databaseId) \(.headSha) \(.status)"')
[ -n "${RUN:-}" ] || die "no CI run of main found"
[ "$RUN_STATUS" = completed ] || die "the CI run $RUN of main is still going: wait for it"
if [ "$RUN_SHA" != "$HEAD_SHA" ]; then
        git merge-base --is-ancestor "$RUN_SHA" "$HEAD_SHA" 2>/dev/null ||
                die "the last CI run ($RUN) is not for this commit or an earlier one"
        others=$(git diff --name-only "$RUN_SHA" "$HEAD_SHA" | grep -v -E '\.md$|^packages/[^/]+/README$|^tools/release\.sh$' || true)
        [ -z "$others" ] || die "the last CI run ($RUN) is for ${RUN_SHA:0:7}, and files CI builds changed since: push so that CI runs"
fi
# Every job passed, or a macOS job never started (no runner: the tag's run
# builds it again); the release job is skipped on main.
bad=$(gh run view "$RUN" --json jobs -q '.jobs[] | select(.conclusion != "success" and .conclusion != "skipped") |
        select((.name | startswith("macos")) and (.steps | length) == 0 | not) | .name')
[ -z "$bad" ] || die "CI run $RUN has jobs that did not pass: $(echo $bad)"
gh run view "$RUN" --json jobs -q '.jobs[] | select(.conclusion != "success" and .conclusion != "skipped") |
        "    (\(.name) got no runner in run '"$RUN"': the release run builds it again)"'

echo "    version $VERSION, commit ${HEAD_SHA:0:7} ($(git log -1 --format=%s | cut -c1-60)), CI run $RUN green"
if [ "$DRY" = 1 ]; then
        echo "==> Dry run: would tag $TAG on ${HEAD_SHA:0:7} and push it"
        exit 0
fi

confirm "Tag $TAG on ${HEAD_SHA:0:7} and push it (CI then builds the draft release)?"
git tag -a "$TAG" -m "EightyOne+ $VERSION"
git push -q origin "$TAG"
echo "==> $TAG pushed: CI is building (the Actions tab)"
if [ "$WATCH" = 1 ]; then
        watch_run "$TAG"
else
        echo "    Follow it: gh run watch \$(gh run list -b $TAG -L 1 --json databaseId -q '.[0].databaseId')"
fi
