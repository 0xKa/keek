#!/bin/bash
set -euo pipefail

root=$(cd "$(dirname "$0")/.." && pwd)
changelog=$root/CHANGELOG.md
cmakelists=$root/CMakeLists.txt
spec=$root/packaging/fedora/keek.spec

usage() {
    echo "Usage: $0 prepare <version> | notes <version> | check <tag>"
    echo "  prepare <version>  test, set the version, date the changelog, commit and tag v<version>"
    echo "  notes <version>    print that version's changelog section"
    echo "  check <tag>        fail unless the tag, CMakeLists.txt, the spec file and CHANGELOG.md agree"
}

fail() {
    echo "release: $*" >&2
    exit 1
}

current_version() {
    sed -n 's/^project(keek VERSION \([0-9.]*\) .*/\1/p' "$cmakelists"
}

spec_version() {
    sed -n 's/^Version: *//p' "$spec"
}

set_spec_version() {
    local version=$1
    local entry
    entry="* $(LC_ALL=C date '+%a %b %d %Y') $(git -C "$root" config user.name) - $version-1\\n- Update to $version"
    sed -i -e "s/^\(Version: *\).*/\1$version/" \
        -e 's/^\(Release: *\).*/\11%{?dist}/' \
        -e "s/^%changelog$/%changelog\n$entry\n/" "$spec"
}

valid_version() {
    [[ $1 =~ ^(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)$ ]]
}

section() {
    awk -v heading="## $1" '
        index($0, "## ") == 1 { inside = ($0 == heading || index($0, heading " ") == 1); next }
        inside { print }
    ' "$changelog" | sed -e '/./,$!d' | sed -e ':a' -e '/^\n*$/{$d;N;ba' -e '}'
}

has_entries() {
    section "$1" | grep -v '^None\.$' | grep -q '[^[:space:]]'
}

says_none() {
    section "$1" | grep -q '^None\.$'
}

notes() {
    local version=$1
    valid_version "$version" || fail "$version is not a version like 1.2.3"
    grep -q "^## $version - " "$changelog" || fail "CHANGELOG.md has no section for $version"
    has_entries "$version" || fail "the $version section of CHANGELOG.md is empty"
    section "$version"
}

check() {
    local tag=$1
    [[ $tag == v* ]] || fail "$tag does not start with v"
    local version=${tag#v}
    valid_version "$version" || fail "$tag is not a tag like v1.2.3"
    [ "$(current_version)" = "$version" ] || fail "CMakeLists.txt says $(current_version), the tag says $version"
    [ "$(spec_version)" = "$version" ] || fail "keek.spec says $(spec_version), the tag says $version"
    notes "$version" >/dev/null
    echo "$tag matches CMakeLists.txt, keek.spec and CHANGELOG.md"
}

run() {
    echo "==> $*"
    "$@"
}

prepare() {
    local version=$1
    local current
    current=$(current_version)
    cd "$root"

    valid_version "$version" || fail "$version is not a version like 1.2.3"
    [ "$(git branch --show-current)" = main ] || fail "releases are made from main"
    [ -z "$(git status --porcelain)" ] || fail "the working tree has uncommitted changes"
    git rev-parse -q --verify "refs/tags/v$version" >/dev/null && fail "v$version already exists"
    [ "$version" != "$current" ] && [ "$(printf '%s\n%s\n' "$current" "$version" | sort -V | tail -n 1)" = "$version" ] ||
        fail "$version is not higher than the current version, $current"
    grep -q '^## Unreleased$' "$changelog" || fail "CHANGELOG.md has no '## Unreleased' section"
    has_entries Unreleased || fail "the Unreleased section of CHANGELOG.md is empty"
    ! says_none Unreleased || fail "the Unreleased section of CHANGELOG.md has entries, so remove its 'None.' line"

    run git fetch --quiet --tags origin main
    git merge-base --is-ancestor origin/main HEAD || fail "main is behind origin/main or has diverged from it"
    git rev-parse -q --verify "refs/tags/v$version" >/dev/null && fail "v$version already exists on origin"

    run cmake --preset dev --fresh
    run cmake --build --preset dev --clean-first
    run ctest --preset dev
    run cmake --build --preset dev --target all_qmllint
    run cmake --build --preset dev --target clang-format
    git diff --quiet || fail "clang-format changed files; commit the formatting first"

    sed -i "s/^project(keek VERSION $current /project(keek VERSION $version /" "$cmakelists"
    sed -i "s/^## Unreleased$/## Unreleased\n\nNone.\n\n## $version - $(date +%F)/" "$changelog"
    [ "$(current_version)" = "$version" ] || fail "could not set the version in CMakeLists.txt"
    set_spec_version "$version"
    [ "$(spec_version)" = "$version" ] || fail "could not set the version in keek.spec"

    run git commit --quiet -m "Release $version" -- "$cmakelists" "$changelog" "$spec"
    run git tag -a "v$version" -m "Keek $version"
    run cmake --build --preset dev

    echo
    echo "Tagged v$version. $("$root/build/bin/keek" --version) is in build/."
    echo "Publish it with: git push --atomic origin main v$version"
}

[ $# -eq 2 ] || {
    usage >&2
    exit 1
}

case $1 in
prepare) prepare "$2" ;;
notes) notes "$2" ;;
check) check "$2" ;;
*)
    usage >&2
    exit 1
    ;;
esac
