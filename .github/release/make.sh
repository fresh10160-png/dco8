#!/bin/sh
# SPDX-License-Identifier: MPL-2.0
# files.txt: sum, address. title.txt: tag, "test" or "final", title. notes.md: the words. Nothing is replaced: a release that is there stays.
set -eu
cd "$(dirname "$0")"; here=$PWD
read -r tag kind title < title.txt
if gh release view "$tag" > /dev/null 2>&1; then echo "$tag is there already"; exit 0; fi
out=$(mktemp -d); cd "$out"
while read -r sum url; do
  [ -n "$sum" ] || continue
  curl -fsSL --retry 3 -o "${url##*/}" "$url"; echo "$sum  ${url##*/}" >> SHA256SUMS
done < "$here/files.txt"
sha256sum -c SHA256SUMS
if [ "$kind" = test ]; then set -- --prerelease; else set --; fi
gh release create "$tag" --target "${GITHUB_SHA:?}" --title "$title" --notes-file "$here/notes.md" "$@" ./*
