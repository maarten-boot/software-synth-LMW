#!/usr/bin/env bash
# SPDX-License-Identifier: AGPL-3.0-or-later
# Spec S9.9 / T-S9.9-deb: install the .deb in clean Ubuntu 24.04, Debian 13 and Ubuntu 26.04 containers and check it:
# apt installs the dependencies, lmw-synth --version, lmw-mcp --version, the files of S9.9 B, the VST3 validator
# (when given), and apt remove --purge leaves none of the package's files.
# Usage:  scripts/test-deb.sh <LMW-Synth-x.y.z-amd64.deb> [validator]          (podman or docker; all three systems)
#         scripts/test-deb.sh --inside <deb> [validator]                       (in the system itself, as root: CI)
set -euo pipefail
root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
inside() {
    local deb=$1 validator=${2:-}
    export DEBIAN_FRONTEND=noninteractive
    . /etc/os-release
    echo "== $PRETTY_NAME: apt install $(basename "$deb")"
    apt-get update -qq
    cp "$deb" /tmp/lmw.deb                      # apt wants a path it can read as _apt
    apt-get install -y -qq --no-install-recommends /tmp/lmw.deb >/dev/null
    local want version
    version=$(dpkg-deb -f /tmp/lmw.deb Version)
    want="LMW-Synth $version"
    got=$(lmw-synth --version); echo "$got"
    [ "$got" = "$want" ] || { echo "FAIL: lmw-synth --version gave '$got', want '$want'"; exit 1; }
    got=$(lmw-mcp --version); echo "$got"
    [ "$got" = "lmw-mcp $version" ] || { echo "FAIL: lmw-mcp --version gave '$got'"; exit 1; }
    for f in /usr/bin/lmw-synth /usr/bin/lmw9p /usr/bin/lmw-mcp /usr/lib/vst3/LMW-Synth.vst3/Contents/x86_64-linux/LMW-Synth.so \
             /usr/share/applications/lmw-synth.desktop /usr/share/icons/hicolor/scalable/apps/lmw-synth.svg \
             /usr/share/icons/hicolor/48x48/apps/lmw-synth.png /usr/share/icons/hicolor/128x128/apps/lmw-synth.png \
             /usr/share/icons/hicolor/256x256/apps/lmw-synth.png \
             /usr/share/doc/lmw-synth/copyright; do
        [ -e "$f" ] || { echo "FAIL: missing $f"; exit 1; }
    done
    # Ubuntu's minimal container images leave out /usr/share/doc (dpkg path-exclude) except copyright; elsewhere: there.
    if ! grep -qs 'path-exclude=/usr/share/doc' /etc/dpkg/dpkg.cfg.d/*; then
        [ -e /usr/share/doc/lmw-synth/LICENSE ] && [ -e /usr/share/doc/lmw-synth/html ] || { echo "FAIL: docs missing"; exit 1; }
    fi
    dpkg -L lmw-synth | grep -q '^/usr/share/doc/lmw-synth/LICENSE$' || { echo "FAIL: LICENSE not in the package"; exit 1; }
    echo "files: ok"
    if [ -n "$validator" ]; then
        "$validator" /usr/lib/vst3/LMW-Synth.vst3 > /tmp/validator.log 2>&1 \
            || { grep -E '^Result|ERROR' /tmp/validator.log || tail -20 /tmp/validator.log; echo "FAIL: VST3 validator"; exit 1; }
        grep '^Result' /tmp/validator.log
    fi
    dpkg -L lmw-synth | while read -r f; do [ -f "$f" ] && echo "$f"; done > /tmp/files
    apt-get remove --purge -y -qq lmw-synth >/dev/null
    left=$(while read -r f; do [ -e "$f" ] && echo "$f"; done < /tmp/files || true)
    [ -z "$left" ] || { echo "FAIL: left after remove:"; echo "$left"; exit 1; }
    echo "remove: nothing left ($(wc -l < /tmp/files) files)"
    echo "== $PRETTY_NAME: ok"
}

if [ "${1:-}" = --inside ]; then shift; inside "$@"; exit; fi
# Pinned by digest (Spec S2.3). Updated 2026-12-11. The Ubuntu 24.04 one is the build image (scripts/build-ubuntu24.sh).
IMAGES=(
    "$(sed -nE 's/^IMAGE="(.*)"$/\1/p' "$root/scripts/build-ubuntu24.sh")"
    "docker.io/library/debian:13@sha256:1c2fd3096624441883bc13fd646c376664b3ee8a990fde0f6246e567349512e9"
    "docker.io/library/ubuntu:26.04@sha256:59ece4bf6b7ecc5850550e13c2703fd252715fa4b0108bddb402651f68274c4c"
)
[ $# -ge 1 ] && [ -f "$1" ] || { sed -n '6,7p' "$0"; exit 2; }
deb=$(cd "$(dirname "$1")" && pwd)/$(basename "$1")
validator=${2:-}
engine="${LMW_CONTAINER:-}"
if [[ -z "$engine" ]]; then
    if command -v podman >/dev/null; then engine=podman
    elif command -v docker >/dev/null; then engine=docker
    else echo "error: need podman or docker" >&2; exit 1; fi
fi
mounts=(-v "$root/scripts/test-deb.sh":/test-deb.sh:ro -v "$deb":/pkg.deb:ro)
args=(/pkg.deb)
if [ -n "$validator" ]; then mounts+=(-v "$(realpath "$validator")":/validator:ro); args+=(/validator); fi
status=0
for image in "${IMAGES[@]}"; do
    "$engine" run --rm "${mounts[@]}" "$image" bash /test-deb.sh --inside "${args[@]}" || { echo "FAILED on $image"; status=1; }
done
exit $status
