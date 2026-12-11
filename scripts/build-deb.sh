#!/usr/bin/env bash
# SPDX-License-Identifier: AGPL-3.0-or-later
# Spec S9.9: the .deb locally, as CI makes it: build in the Ubuntu 24.04 container (scripts/build-ubuntu24.sh),
# then package there (dpkg-shlibdeps must see Ubuntu 24.04's libraries). Optionally test the install.
# Result: build-u24/LMW-Synth-<version>-amd64.deb
#
# Usage:  scripts/build-deb.sh [--no-build] [--test]
#   --no-build  use the existing build-u24/ output
#   --test      install the .deb in clean Ubuntu 24.04, Debian 13 and Ubuntu 26.04 containers (scripts/test-deb.sh)
# Needs podman (preferred) or docker. Override with LMW_CONTAINER=docker.
set -euo pipefail
root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
build=1 test=0
for a in "$@"; do
    case "$a" in --no-build) build=0 ;; --test) test=1 ;; *) sed -n '7,10p' "$0"; exit 2 ;; esac
done
engine="${LMW_CONTAINER:-}"
if [[ -z "$engine" ]]; then
    if command -v podman >/dev/null; then engine=podman
    elif command -v docker >/dev/null; then engine=docker
    else echo "error: need podman or docker" >&2; exit 1; fi
fi
IMAGE=$(sed -nE 's/^IMAGE="(.*)"$/\1/p' "$root/scripts/build-ubuntu24.sh")   # the same pinned image
[ "$build" = 0 ] || bash "$root/scripts/build-ubuntu24.sh"
[ -x "$root/build-u24/Standalone/LMW-Synth" ] || { echo "no build in build-u24/ (run without --no-build)" >&2; exit 1; }

stage="$(mktemp -d)"
trap 'rm -rf "$stage"' EXIT
"$engine" run --rm -v "$root":/src:ro -v "$stage":/out \
    -e HOST_UID="$(id -u)" -e HOST_GID="$(id -g)" -e ENGINE="$engine" \
    "$IMAGE" bash -euo pipefail -c '
        export DEBIAN_FRONTEND=noninteractive
        echo "== installing packaging tools"
        bash /src/scripts/prepare.sh --install --quiet
        b=/src/build-u24
        python3 -I /src/scripts/md2html.py /tmp/docs >/dev/null
        bash /src/scripts/make-deb.sh "$b/Standalone/LMW-Synth" "$b/VST3/LMW-Synth.vst3" "$b/lmw9p" "$b/lmw-mcp" /tmp/docs /out
        if [[ "$ENGINE" == docker ]]; then chown -R "$HOST_UID:$HOST_GID" /out; fi
    '
cp "$stage"/*.deb "$root/build-u24/"
deb=$(ls "$root"/build-u24/LMW-Synth-*.deb | tail -1)
echo "Done: $deb"
[ "$test" = 0 ] || bash "$root/scripts/test-deb.sh" "$deb"
