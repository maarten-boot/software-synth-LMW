#!/usr/bin/env bash
# SPDX-License-Identifier: AGPL-3.0-or-later
# Spec S9.9: the Linux .deb from a finished build (Ubuntu 24.04; installs on Ubuntu 24.04, Debian 13, Ubuntu 26.04).
# Usage: scripts/make-deb.sh <standalone LMW-Synth> <LMW-Synth.vst3> <lmw9p> <lmw-mcp> <docs dir or -> <out dir>
#   docs dir: the HTML documents (scripts/md2html.py output), "-" for none.
# Result: <out dir>/LMW-Synth-<version>-amd64.deb (version from CMakeLists.txt). Needs dpkg-dev (dpkg-shlibdeps).
set -euo pipefail
[ $# -eq 6 ] || { sed -n '3,7p' "$0"; exit 2; }
root=$(cd "$(dirname "$0")/.." && pwd)
app=$1 vst3=$2 p9=$3 mcp=$4 docs=$5 out=$6
version=$(sed -nE 's/^project\(LMWSynth VERSION ([0-9]+\.[0-9]+\.[0-9]+).*/\1/p' "$root/CMakeLists.txt")
arch=$(dpkg --print-architecture)
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
pkg="$work/pkg"

install -d "$pkg/DEBIAN" "$pkg/usr/bin" "$pkg/usr/lib/vst3" "$pkg/usr/share/applications" \
    "$pkg/usr/share/icons/hicolor/scalable/apps" "$pkg/usr/share/doc/lmw-synth"
install -m 755 "$app" "$pkg/usr/bin/lmw-synth"
install -m 755 "$p9" "$pkg/usr/bin/lmw9p"
install -m 755 "$mcp" "$pkg/usr/bin/lmw-mcp"
cp -R "$vst3" "$pkg/usr/lib/vst3/"
install -m 644 "$root/packaging/linux/lmw-synth.desktop" "$pkg/usr/share/applications/"
install -m 644 "$root/packaging/linux/lmw-synth.svg" "$pkg/usr/share/icons/hicolor/scalable/apps/"
for n in 48 128 256; do                         # Spec S9.10: PNG for desktops and docks that skip the SVG
    install -D -m 644 "$root/packaging/icons/lmw-synth-$n.png" "$pkg/usr/share/icons/hicolor/${n}x$n/apps/lmw-synth.png"
done
install -m 644 "$root/LICENSE" "$root/README.md" "$root/THIRD_PARTY.md" "$pkg/usr/share/doc/lmw-synth/"
gzip -9n -c "$root/architecture/Changes.md" > "$pkg/usr/share/doc/lmw-synth/changelog.gz"
[ "$docs" = - ] || cp -R "$docs" "$pkg/usr/share/doc/lmw-synth/html"
# Debian copyright file (machine-readable format), pointing at the full licence texts.
cat > "$pkg/usr/share/doc/lmw-synth/copyright" <<TXT
Format: https://www.debian.org/doc/packaging-manuals/copyright-format/1.0/
Upstream-Name: LMW-Synth
Source: https://github.com/maarten-boot/software-synth-LMW

Files: *
Copyright: LMW-Synth authors
License: AGPL-3.0-or-later
 See /usr/share/doc/lmw-synth/LICENSE; third-party parts (JUCE and others): THIRD_PARTY.md.
TXT
find "$pkg" -type d -exec chmod 755 {} +
find "$pkg/usr/lib/vst3" -type f -exec chmod 644 {} +
find "$pkg/usr/lib/vst3" -type f -name '*.so' -exec chmod 755 {} +
find "$pkg/usr/share" -type f -exec chmod 644 {} +

# Depends from the binaries' libraries (dpkg-shlibdeps needs a debian/control in the working directory).
mkdir -p "$work/debian"
printf 'Source: lmw-synth\n\nPackage: lmw-synth\nArchitecture: any\n' > "$work/debian/control"
so=$(find "$pkg/usr/lib/vst3" -name '*.so')
depends=$(cd "$work" && dpkg-shlibdeps -O -e"$pkg/usr/bin/lmw-synth" -e"$pkg/usr/bin/lmw9p" -e"$pkg/usr/bin/lmw-mcp" \
              -e"$so" 2>/dev/null | sed -n 's/^shlibs:Depends=//p')
[ -n "$depends" ] || { echo "dpkg-shlibdeps found no dependencies" >&2; exit 1; }
# JUCE opens these at run time (dlopen), so dpkg-shlibdeps cannot see them: X11 for the windows, libcurl for HTTPS
# (Assistant, S12.2); libXss (screen saver) and libsecret (keyring) are optional.
depends="$depends, libx11-6, libxext6, libxrandr2, libxinerama1, libxcursor1, libxi6, libcurl4t64 | libcurl4 | libcurl3t64-gnutls | libcurl3-gnutls"
recommends="libxss1, libsecret-1-0"
size=$(du -sk --exclude=DEBIAN "$pkg" | cut -f1)
cat > "$pkg/DEBIAN/control" <<TXT
Package: lmw-synth
Version: $version
Architecture: $arch
Maintainer: LMW-Synth <https://github.com/maarten-boot/software-synth-LMW/issues>
Installed-Size: $size
Depends: $depends
Recommends: $recommends
Section: sound
Priority: optional
Homepage: https://github.com/maarten-boot/software-synth-LMW
Description: semi-modular software synthesizer (standalone and VST3)
 LMW-Synth is a semi-modular synthesizer with VCOs, filters, envelopes, LFOs,
 sequencers, drums, effects and a patch matrix. This package has the standalone
 program (lmw-synth), the VST3 plugin (/usr/lib/vst3), the 9P client lmw9p and
 the MCP server lmw-mcp for AI assistants.
TXT
mkdir -p "$out"
deb="$out/LMW-Synth-$version-$arch.deb"
dpkg-deb --root-owner-group -Zxz --build "$pkg" "$deb" >/dev/null
echo "$deb"
dpkg-deb --info "$deb" | sed -n '/Package:/,/Description:/p'
