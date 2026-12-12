#!/usr/bin/env bash
# SPDX-License-Identifier: AGPL-3.0-or-later
# Spec S9.10: the program icon from packaging/linux/lmw-synth.svg, written to packaging/icons/ (committed, so CI
# needs no converter): lmw-synth-<n>.png for n = 16 24 32 48 64 128 256 1024 and lmw-synth.ico (16 ... 256 px).
# Usage: scripts/make-icons.sh   (run again after changing the SVG, then commit packaging/icons/)
# Needs rsvg-convert (librsvg2-bin; else it runs in the pinned Ubuntu 24.04 container with podman or docker)
# and ImageMagick (magick or convert) for the .ico. ImageMagick's own SVG renderer is not used: it draws this
# SVG blank.
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
svg="$root/packaging/linux/lmw-synth.svg"
out="$root/packaging/icons"
sizes="16 24 32 48 64 128 256 1024"
ico_sizes="16 24 32 48 64 256"
IMAGE="docker.io/library/ubuntu:24.04@sha256:fe81560990fae86dc4743202b2cb4d3df98d0bcf949173cecef15ce1127ef852"
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
cp "$svg" "$work/icon.svg"

render='for n in '"$sizes"'; do rsvg-convert -w "$n" -h "$n" -o "$W/lmw-synth-$n.png" "$W/icon.svg"; done'
if command -v rsvg-convert >/dev/null; then
    W="$work" bash -c "$render"
else
    engine=${LMW_CONTAINER:-$(command -v podman >/dev/null && echo podman || echo docker)}
    "$engine" run --rm -v "$work":/w -e W=/w -e HOST_UID="$(id -u)" -e HOST_GID="$(id -g)" -e ENGINE="$engine" \
        "$IMAGE" bash -euo pipefail -c '
            export DEBIAN_FRONTEND=noninteractive
            apt-get update -qq >/dev/null && apt-get install -y -qq --no-install-recommends librsvg2-bin >/dev/null
            '"$render"'
            if [ "$ENGINE" = docker ]; then chown "$HOST_UID:$HOST_GID" /w/*.png; fi'
fi

im=$(command -v magick || command -v convert)
mkdir -p "$out"
for n in $sizes; do cp "$work/lmw-synth-$n.png" "$out/"; done
# ICO: each frame drawn at its own size (sharper than one image scaled down); 256 stored as PNG inside the ICO.
"$im" $(for n in $ico_sizes; do echo "$work/lmw-synth-$n.png"; done) "$out/lmw-synth.ico"
ls -l "$out"
