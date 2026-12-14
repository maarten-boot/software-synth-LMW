# Conversation 2026-12-14

- Release 1.16.0: release run 49167470611 and build run 49167313971 green (Windows, Ubuntu 24.04, Fedora 45, macOS; deb install on Ubuntu 24.04 / 26.04, Debian 13); LMW-Synth 1.16.0 published (Latest) with 7 assets (.deb, setup.exe, windows.zip, macos, fedora-45, ubuntu-24.04 tarballs, SHA256SUMS.txt). Releases: 1.16.0, 1.15.0; tags v1.13.0 / v1.14.0 kept.
- User: project path changed to ~/share-local/DEV/github.com/maarten-boot/software-synth-LMW (NFS via autofs replaced by virtiofs), the same path on VM and host. build/ was configured under the old /net/... path: reconfigure before the next build. Claude memory updated and copied to the new project folder.
- User: "back on the new path, inspect and report" → repo clean apart from the two logs, main = origin/main (b4f007e, Release 1.16.0); build/ and build-host/ CMakeCache still point at /net/192.168.122.1/... (reconfigure needed); releases 1.16.0 + 1.15.0, last CI runs green; open Plan items L3, L4, L6, L17 (bus links), L47, L48, L49, L59, L60.
- User: "reconfigure with --fresh and run ctest" → --fresh alone not enough: nested caches (_deps/juce-subbuild, vst3_helpers/LMWSynth) kept the /net/... path; removed _deps (JUCE downloaded again, hash checked) and vst3_helpers, configured again; build/ and build-host/ have no /net/ reference left; build ok, ctest 64/64.
- User: "run the host test when build-host is done" → queued: waits for the build-host build, then LMWHostTest on an own Xvfb :141 (scratch HOME).
- User: "commit the conversation logs" → 2026-12-13 (release push / cleanup line) and 2026-12-14 committed.
- Host test (after the reconfigure): T-S9.2-host all passed, rc 0; loudness of every instrument preset within ±2 dB; own Xvfb :141 stopped.
- User: "commit the log" → committed.
- User: "status?" → main = origin/main (6a6a9b3, pushed), tree clean, nothing running; builds and tests OK on the new path.
- User: "ok next is L48 then L49" → Phase 85 = L48 (own default layout): spec S6.43 proposed with choices; L49 after.
- User: "all recommended" → S6.44 (S6.43 was taken: boxes, Phase 80; its missing index line added) committed with the Plan row 85 and T-S6.44-default planned; implementing.
- User: "add copy paste text in Terms, some text is very long formatted it may need some better formatting for humans" → checked: the Terms window draws each term as painted text (no selection, no copy); Terms.h joins all lines of a term into one paragraph (blank lines and list items lost; Additive 1964 characters in one block); spec proposed with choices (L62), order to confirm.
- User: "copy paste means we can select text and paste them in some other edit tool" → L62 A a confirmed (select with the mouse, Ctrl+C, paste elsewhere); B-E and the order still open.
- User: "rest recommended" → L62 spec S7.17 committed (after Phase 85, before L49). Phase 85 host test: T-S9.2-host all passed (layout_default factory), 71 / 71 within 2 dB; the first run hung in my script (waited on pid 0), fixed.
- User: "commit" → Phase 85 (L48) committed; Plan rows 85 and L48 to Plan-done. Next: L62 (S7.17).
