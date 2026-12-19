# SPDX-License-Identifier: AGPL-3.0-or-later
"""python3 -m lmw_gui [address] | --list | --check [address]  (Spec S10.15)."""
from __future__ import annotations

import sys

if sys.version_info < (3, 11):
    sys.exit("lmw-gui needs Python 3.11 or newer")

from . import model, ninep


def check(address: str | None) -> int:
    """No window: read /info, write vcf1.cutoff, read it back, put it back (the host test's step)."""
    address = address or next(iter(ninep.find_sockets()), None)
    if not address:
        print("lmw-gui: no synth socket found")
        return 1
    with ninep.Client(address) as c:
        params = model.parse_info(c.read_text("/info"))
        cutoff = next(p for p in params if p.id == "vcf1.cutoff")
        old = c.read_text("/params/vcf1/cutoff").strip()
        c.write("/params/vcf1/cutoff", "1234")
        back = c.read_text("/params/vcf1/cutoff").strip()
        c.write("/params/vcf1/cutoff", old)
        presets = model.parse_presets(c.read_text("/presets"))
        ok = back == "1234" and cutoff.kind == "float"
        print(f"lmw-gui check: {len(params)} parameters, vcf1.cutoff wrote 1234 read {back}, "
              f"{sum(len(v) for v in presets.instruments.values())} instrument presets: {'ok' if ok else 'FAIL'}")
        return 0 if ok else 1


def main(argv: list[str]) -> int:
    if argv[:1] in (["-h"], ["--help"]):
        print(__doc__)
        return 0
    if argv[:1] == ["--list"]:
        print("\n".join(ninep.find_sockets()) or "no synth socket found")
        return 0
    if argv[:1] == ["--check"]:
        try:
            return check(argv[1] if len(argv) > 1 else None)
        except (OSError, ninep.NinePError, StopIteration, ValueError) as e:
            print(f"lmw-gui check: FAIL {e}")
            return 1
    from .app import run
    return run(argv[0] if argv else None)


sys.exit(main(sys.argv[1:]))
