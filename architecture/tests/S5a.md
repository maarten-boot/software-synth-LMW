# Tests S5a — software-synth-LMW

Index: ../Tests.md.

| ID | Spec | Test | Status |
|---|---|---|---|
| T-S5a.3 | S5a.3 | Sustain-level change on a held note glides without a jump | pass (`test_modules`) |
| T-S5a.1 | S5a.1 | Parameter IDs, ranges and defaults match Spec (51: voice.count, vcoN.*, mix.*, noise.*, vcfN.*, vca.*, env1.*, env2.*, lfo1.*, lfo2.*, out.gain, reverb.*) | planned (no automated test yet; defaults checked by the bit-identical default renders) |
| T-S5a.2 | S5a.2 | A note-on at sample k of a block starts sound at sample k (not at block start) | planned (implemented in processBlock, no test yet) |
| T-S5a.1-skew | S5a.1, S5.20 | /info (read with lmw9p from a running standalone) lists vcoN.fm with centre 1.0 and vcoN.pm with centre 2.0 (skewed ranges); the host test's exact round trip of written values still passes | pass (2026-11-21, Linux native; 26 of 26) |
