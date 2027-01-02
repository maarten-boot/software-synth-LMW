#!/usr/bin/env bash
# SPDX-License-Identifier: AGPL-3.0-or-later
# T-S2.6-makefile: every target of the top-level Makefile exists (make -n), clean / distclean touch only the
# build folders. Runs nothing itself.
set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")/.."
fail=0
for t in all build test host pictures u24 deb format modules-doc prepare help clean distclean; do
    if ! make -n "$t" >/dev/null 2>&1; then echo "FAIL: make -n $t"; fail=1; fi
done
[ "$(make -n -s JOBS=8 build 2>/dev/null | grep -c -- '-j8')" -ge 1 ] || { echo "FAIL: JOBS=8 not passed"; fail=1; }
[ "$(make -n build 2>/dev/null | grep -c -- '-j2')" -ge 1 ] || { echo "FAIL: default JOBS is not 2"; fail=1; }
# rm only build, build-host, build-u24
while read -r line; do
    case "$line" in
        *"rm -rf"*)
            for w in ${line#*rm -rf}; do
                case "$w" in build|build-host|build-u24|'#'*) ;; *) [[ "$w" == /tmp/software-synth-LMW/* ]] || { echo "FAIL: removes $w"; fail=1; } ;; esac
                [[ "$w" == '#'* ]] && break
            done ;;
    esac
done < <(make -n clean distclean 2>/dev/null)
[ "$(make -n distclean | grep -c 'rm -rf build build-host build-u24')" = 1 ] || { echo "FAIL: distclean"; fail=1; }
[ "$fail" = 0 ] && echo "Makefile: all targets, clean / distclean only the build folders"
exit "$fail"
