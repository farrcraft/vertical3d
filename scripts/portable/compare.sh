#!/usr/bin/env bash
# Compares two directories of app bundles, and prints what differs between them:
#
#   bash scripts/portable/compare.sh <directory> <directory>
#
# release.sh gives it the bundles and what it unpacked from their archive, and formula.sh that and
# what Homebrew installed. It compares every directory by its path, every file by its path and its
# SHA-256, and every link by its path and where it leads. It exits with status 1 when anything
# differs.
#
# It follows no link. A bundle reaches OpenUSD's plugins and MaterialX's libraries by a link as well
# as by their own path. macOS's diff -r follows both, prints "Directory loop detected" at the second
# and compares nothing there, and takes a link and a copy of what it leads to for the same.
#
# Finder leaves files of its own in a directory it shows, and those beside the bundles are left out.
# One inside a bundle is compared as any other file.
set -euo pipefail

if [ "$#" != 2 ] || [ ! -d "$1" ] || [ ! -d "$2" ]; then
    echo "Give the two directories to compare" >&2
    exit 2
fi

# What a directory holds, a line for each thing in it
listing() {
    (
        cd "$1"
        {
            find . -type d -exec printf 'directory  %s\n' {} +
            find . -type l -exec sh -c 'for link; do printf "link  %s -> %s\n" "$link" "$(readlink "$link")"; done' sh {} +
            find . -type f ! -path ./.DS_Store ! -path ./.localized -exec shasum -a 256 {} +
            # A bundle holds none of these, and one that came from elsewhere is not passed over
            find . ! -type d ! -type l ! -type f -exec printf 'neither a file, a directory nor a link  %s\n' {} +
        } | LC_ALL=C sort
    )
}

scratch=$(mktemp -d)
trap 'rm -rf "$scratch"' EXIT
listing "$1" > "$scratch/first"
listing "$2" > "$scratch/second"
if ! cmp -s "$scratch/first" "$scratch/second"; then
    echo "Only in $1, or other than in the second:"
    LC_ALL=C comm -23 "$scratch/first" "$scratch/second"
    echo "Only in $2, or other than in the first:"
    LC_ALL=C comm -13 "$scratch/first" "$scratch/second"
    exit 1
fi
echo "$(wc -l < "$scratch/first" | tr -d ' ') files, directories and links are the same"
