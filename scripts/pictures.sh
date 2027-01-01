#!/usr/bin/env bash
# SPDX-License-Identifier: AGPL-3.0-or-later
# Spec S7.12 (Phase 31): takes the pictures of the README and the tutorial, each with its lesson's sound and
# the step it shows, so they can be redone after GUI changes. Linux; needs Xvfb and ImageMagick (convert).
# Starts the built standalone on its own X display with its own HOME, drives it over 9P (lmw9p: /preset,
# /params, /cables, /view) and reads each picture from /snapshot (the window as PNG, without its title bar);
# panel pictures are cropped to the panels /view reports.
# Usage: scripts/pictures.sh [build dir (default build)] [output dir (default docs/images)]
# Environment: LMW_PICTURES_DISPLAY (default :97, must be free); LMW_PICTURES_ONLY=modules (S7.18: only the module
# pictures of docs/Modules.md). Work files in /tmp/<project folder>/pictures,
# removed at the end.
set -euo pipefail

root=$(cd "$(dirname "$0")/.." && pwd)
build=${1:-$root/build}
out=${2:-$root/docs/images}
display=${LMW_PICTURES_DISPLAY:-:97}
app=$build/LMWSynth_artefacts/Release/Standalone/LMW-Synth
lmw9p=$build/lmw9p
work=/tmp/$(basename "$root")/pictures
for tool in Xvfb convert; do command -v "$tool" >/dev/null || { echo "pictures.sh: needs $tool"; exit 2; }; done
[ -x "$app" ] && [ -x "$lmw9p" ] || { echo "pictures.sh: build first (no $app or $lmw9p)"; exit 2; }
mkdir -p "$out"
rm -rf "$work"
mkdir -p "$work/home"

xvfb=""; synth=""
cleanup() {
    if [ -n "$synth" ]; then kill "$synth" 2>/dev/null || true; wait "$synth" 2>/dev/null || true; fi   # it saves its settings on the way out
    if [ -n "$xvfb" ]; then kill "$xvfb" 2>/dev/null || true; wait "$xvfb" 2>/dev/null || true; fi
    rm -rf "$work"
    rmdir "$(dirname "$work")" 2>/dev/null || true
}
trap cleanup EXIT

Xvfb "$display" -screen 0 1920x1080x24 >/dev/null 2>&1 &   # the smallest supported screen (user 2026-11-26)
xvfb=$!
sleep 1
kill -0 "$xvfb" 2>/dev/null || { xvfb=""; echo "pictures.sh: Xvfb could not start on $display (in use? set LMW_PICTURES_DISPLAY)"; exit 1; }
DISPLAY=$display HOME=$work/home "$app" >/dev/null 2>&1 &
synth=$!

# The synth's own 9P socket (Spec S10.13: <pid>-<n>.sock), so another running LMW-Synth is never touched.
sockets=${XDG_RUNTIME_DIR:+$XDG_RUNTIME_DIR/lmw-synth}
sockets=${sockets:-/tmp/lmw-synth-$(id -u)}
sock=""
for _ in $(seq 1 100); do
    sock=$(ls "$sockets"/"$synth"-*.sock 2>/dev/null | head -1 || true)
    [ -n "$sock" ] && break
    sleep 0.2
done
[ -n "$sock" ] || { echo "pictures.sh: the synth did not start (no 9P socket in $sockets)"; exit 1; }
p9() { "$lmw9p" "unix!$sock" "$@"; }

p9 write view "size 1920 1000"                         # the whole default rack: no scroll bars (S6.5, 51b)
p9 write view "keyboard on"
p9 write view "scales on"                               # Spec S6.20: the beginner aids shown
p9 write view "rings on"
p9 write view "scroll 0 0"                             # Spec S6.21: the rack from its top-left

# shot <file> [panel title or area name prefixes ("=title": exactly)...]: the window, or the smallest area holding those panels / areas (+ 8 px; $below px more
# below them, for cables that sag under a row of Schematic blocks).
shot() {
    local file=$1; shift
    p9 write view "pointer away"                         # no hover marks or tooltip
    p9 write view "focus none"                           # no keyboard cursor
    sleep 0.8                                            # the editor's timer refreshes labels; a tooltip goes
    p9 cat snapshot > "$work/full.png"
    if [ $# -eq 0 ]; then
        cp "$work/full.png" "$out/$file"
    else
        # Panels right of the view (a wide default row, S6.5): scroll the rack until they fit, then shoot again.
        local fit
        fit=$(p9 cat view | awk -v want="$(printf '%s\n' "$@")" '
            BEGIN { n = split(want, w, "\n") }
            $1 == "size" { width = $2 }
            $1 == "scroll" { sx = $2; sy = $3 }
            $1 == "panel" || $1 == "area" {
                title = $6; for (i = 7; i <= NF; ++i) title = title " " $i
                for (k = 1; k <= n; ++k) if (w[k] != "" && (substr(w[k], 1, 1) == "=" ? title == substr(w[k], 2) : index(title, w[k]) == 1) && $2 + $4 > x1) x1 = $2 + $4
            }
            END { if (x1 + 16 > width) printf "%d %d", sx + x1 + 16 - width, sy }')
        if [ -n "$fit" ]; then
            p9 write view "scroll $fit"
            p9 write view "pointer away"
            sleep 0.5
            p9 cat snapshot > "$work/full.png"
        fi
        local box
        box=$(p9 cat view | awk -v below="${below:-0}" -v want="$(printf '%s\n' "$@")" '
            BEGIN { n = split(want, w, "\n") }
            $1 == "panel" || $1 == "area" {
                title = $6; for (i = 7; i <= NF; ++i) title = title " " $i
                for (k = 1; k <= n; ++k) if (w[k] != "" && (substr(w[k], 1, 1) == "=" ? title == substr(w[k], 2) : index(title, w[k]) == 1)) {
                    if (!seen || $2 < x0) x0 = $2; if (!seen || $3 < y0) y0 = $3
                    if (!seen || $2 + $4 > x1) x1 = $2 + $4; if (!seen || $3 + $5 > y1) y1 = $3 + $5
                    seen = 1
                }
            }
            END { if (seen) printf "%dx%d+%d+%d", x1 - x0 + 16, y1 - y0 + 16 + below, (x0 > 8 ? x0 - 8 : 0), (y0 > 8 ? y0 - 8 : 0) }')
        [ -n "$box" ] || { echo "pictures.sh: no panel $* on this tab"; exit 1; }
        convert "$work/full.png" -crop "$box" +repage "$out/$file"
        [ -z "$fit" ] || p9 write view "scroll 0 0"
    fi
    echo "  $out/$file"
}

# Spec S7.18 (Phase 88): docs/Modules.md — each panel with the Default sound, its other pages and views.
# LMW_PICTURES_ONLY=modules: only these.
mod=$out/modules
mkdir -p "$mod"
modshot() {   # modshot <file> <row> <titles...>: rows 3 and 4 are below the first screen
    local file=$1 row=$2; shift 2
    case $row in 3) p9 write view "scroll 0 600" ;; 4) p9 write view "scroll 0 900" ;; *) p9 write view "scroll 0 0" ;; esac
    out=$mod shot "$file" "$@"
    p9 write view "scroll 0 0"
}
echo "Modules (Default)"
p9 write preset "Default"
p9 write view "tab Synth"
for spec in "vco:0:VCO 1" "noise:0:NOISE" "mixer:0:MIXER" "vcf:1:VCF 1" "vcf2:1:VCF 2" "formant:1:FORMANT" "mix2:1:MIX 2" \
            "mvca:1:MVCA 1" "scope:1:SCOPE" "keys:2:KEYS" "env:2:ENV 1" "lfo1:2:LFO 1" "lfo2:2:LFO 2" "vca:2:=VCA" \
            "out:2:OUT" "resonator:3:RESONATOR" "additive:3:ADDITIVE" "fm6:4:FM 6"; do
    IFS=: read -r file row title <<<"$spec"
    modshot "$file.png" "$row" "$title"
done
p9 write view "env 1 shape"; modshot env-shape.png 2 "ENV 1"
p9 write view "env 1 time";  modshot env-time.png 2 "ENV 1"
p9 write view "env 1 basic"
# SINES, SEQ and PLAYER are one column wide while unused (S5.36): VCO 1 on Sines, SEQ running, a file loaded.
p9 write params/vco1/wave Sines; modshot sines.png 3 SINES
p9 write preset "seq Acid line"; p9 write seq run; sleep 0.6
modshot seq.png 3 "=SEQ"
p9 write seq stop
mkdir -p "$work/home/Documents/LMW-Synth MIDI"
python3 -I - "$work/home/Documents/LMW-Synth MIDI/Little tune.mid" <<'PY'
import struct, sys
notes = [72, 76, 79, 84, 79, 76, 72, 67]
body = b""
for n in notes:
    body += b"\x00\x90" + bytes([n, 90]) + b"\x81\x70\x80" + bytes([n, 0])   # an eighth note (240 ticks)
body += b"\x00\xff\x2f\x00"
open(sys.argv[1], "wb").write(b"MThd" + struct.pack(">IHHH", 6, 0, 1, 480) + b"MTrk" + struct.pack(">I", len(body)) + body)
PY
p9 write player "load $work/home/Documents/LMW-Synth MIDI/Little tune.mid"
modshot player.png 4 PLAYER
p9 write preset "Default"
p9 write params/vco2/wave Sines                         # SINES for VCO 2: its own registration
p9 write params/sines2/link Off
p9 write params/sines2/level1 0.8
p9 write params/sines2/level4 0.6
p9 write view "sines 2";     modshot sines-vco2.png 3 SINES
p9 write view "sines 1"
p9 write preset "Default"
p9 write params/vco1/wave "Op FM"                        # Spec S5.48: OPERATOR solid with VCO 1 on Op FM
p9 write params/vco1/ratio 3.5; p9 write params/vco1/index 3
modshot operator.png 3 OPERATOR
p9 write preset "Default"
p9 write params/seq2/on On;  modshot seq2.png 4 "SEQ 2"
p9 write params/seq2/on Off
p9 write view "tab Effects"
for e in COMB ENSEMBLE DELAY REVERB; do out=$mod shot "$(echo "$e" | tr 'A-Z' 'a-z').png" "$e"; done
out=$mod shot effects.png COMB ENSEMBLE DELAY REVERB MAIN SYNTH fxmatrix fxschematic
p9 write view "tab Drums";         out=$mod shot drums.png drums
# Spec S5.49 (Phase 102): a pattern on the Steps tab — bass, chords, a melody with triplets and ties, a CV ramp.
steps_demo='t1 = C2/8 C2/16 G1/16 C2/8. A#1/16 C2/8@120 D#2/8 F2/8 G2/8
t2 = C4+D#4+G4/4@80%30 -/4 A#3+D4+F4/4@80%30 -/4
t3 = G4/16t C5/16t D#5/16t G5/8 -/8 F5/16@70 D#5/16@60 C5/8~ C5/8
t4 = -/4 -/4^0.3 -/4^0.6 -/4^1'
p9 write steps "$steps_demo"
p9 write view "tab Synth"; p9 write steps run; sleep 0.6; modshot steps-panel.png 4 STEPS; p9 write steps stop   # Phase 108
p9 write view "tab Steps";         out=$mod shot steps.png steps
p9 write steps clear
p9 write view "tab Additive";      out=$mod shot additive-tab.png
printf 'fm6/algorithm 5
fm6/level2 0.25
fm6/decay2 0.8
fm6/sustain2 0.1
fm6/level3 0.7
fm6/level4 0.15
fm6/ratio4 14
fm6/decay4 0.2
fm6/sustain4 0
fm6/feedback 0.2
' | while read -r id v; do p9 write "params/$id" "$v" </dev/null; done                 # S5.50: something to see
p9 write view "tab FM 6";          out=$mod shot fm6-tab.png fm6
p9 write view "compact on"; p9 write view "size 1280 720"; sleep 0.8   # S5.50 Phase 121: compact, no sideways scroll
out=$mod shot fm6-tab-compact.png fm6
p9 write view "compact off"; p9 write view "size 1920 1000"; sleep 0.8
p9 write preset "Default"
p9 write view "tab Sound routing"; out=$mod shot routing.png routing
p9 write view "tab Matrix";        out=$mod shot matrix.png
p9 write view "tab Schematic";     out=$mod shot schematic.png
p9 write view "tab Synth"                               # the keyboard with the bar left of it (Glide, wheels): full width
p9 write view "pointer away"; p9 write view "focus none"; sleep 0.8
p9 cat snapshot > "$work/full.png"
box=$(p9 cat view | awk '$1 == "size" { w = $2 } $1 == "area" && $6 == "keyboard" { printf "%dx%d+0+%d", w, $5 + 16, $3 - 8 }')
convert "$work/full.png" -crop "$box" +repage "$mod/keyboard.png"
echo "  $mod/keyboard.png"
if [ "${LMW_PICTURES_ONLY:-}" = modules ]; then echo "done"; exit 0; fi

echo "README (String section)"
p9 write preset "String section"
p9 write view "tab Synth";     shot synth.png
p9 write view "tab Effects";   shot effects.png COMB ENSEMBLE DELAY REVERB MAIN SYNTH fxmatrix fxschematic
p9 write view "tab Matrix";    shot matrix.png
p9 write view "tab Schematic"; shot schematic.png

echo "Lesson 1: first sound"
p9 write preset "Tutorial 1"
p9 write view "tab Synth";     shot lesson1-synth.png
p9 write view "tab Schematic"; shot lesson1-schematic.png

echo "Lesson 3: the filter (Cutoff 1 kHz, Reso 20 %)"
p9 write preset "Tutorial 3"
p9 write view "tab Synth";     shot lesson3-vcf.png "VCF 1"

echo "Lesson 4: envelopes"
p9 write preset "Tutorial 4"
shot lesson4-env.png "ENV 1" "ENV 2"
echo "Lesson 4: the scope (Spec S6.32): ENV 1 at Time 1 s, a note held 0.3 s"
p9 write view "scope on"
p9 write cables "scope.in=env1.out"
p9 write params/scope/time "1 s"
p9 write view "pointer away"
p9 write view "focus none"
fit=$(p9 cat view | awk '$1 == "size" { w = $2 } $1 == "panel" && $6 == "SCOPE" && $2 + $4 + 16 > w { print $2 + $4 + 16 - w }')
[ -z "$fit" ] || p9 write view "scroll $fit 0"
sleep 0.5
box=$(p9 cat view | awk '$1 == "panel" && $6 == "SCOPE" { printf "%dx%d+%d+%d", $4 + 16, $5 + 16, $2 - 8, $3 - 8 }')
p9 write keys "on 57 100"; sleep 0.3; p9 write keys "off 57"; sleep 0.55   # the whole envelope on the screen
p9 cat snapshot > "$work/full.png"
convert "$work/full.png" -crop "$box" +repage "$out/lesson4-scope.png"
echo "  $out/lesson4-scope.png"
p9 write cables "scope.in="
p9 write params/scope/time "20 ms"
p9 write view "scope off"
p9 write view "scroll 0 0"

echo "Lesson 5: vibrato (FM 0.3 st, Delay 1 s) and tremolo (50 %)"
p9 write preset "Tutorial 5"
p9 write params/vco1/fm 0.3
p9 write params/lfo1/delay 1
p9 write params/vca/tremolo 0.5
shot lesson5-lfo1.png "LFO 1"
shot lesson5-vca.png "=VCA"

echo "Lesson 6: cables (LFO 2 -> VCF 1 Cut at 30 %)"
p9 write preset "Tutorial 6"
p9 write cables "vcf1.cutoff=lfo2.out@0.3"
p9 write view "tab Matrix";    shot lesson6-matrix.png
# S6.48: the collapsed groups (SEQ, SEQ 2, STEPS 1-4 as narrow bands with ▸), the upper right of the matrix
p9 write view "pointer away"; p9 write view "focus none"; sleep 0.8
p9 cat snapshot > "$work/full.png"
box=$(p9 cat view | awk '$1 == "area" && $6 == "matrix" { w = int($4 * 0.42); printf "%dx%d+%d+%d", w, 300, $2 + $4 - w, $3 }')
convert "$work/full.png" -crop "$box" +repage "$out/lesson6-matrix-bands.png"
echo "  $out/lesson6-matrix-bands.png"

echo "Lesson 7: FORMANT"
p9 write preset "Tutorial 7"
p9 write view "tab Synth";     shot lesson7-formant.png FORMANT

echo "Lesson 8: FM (VCO 2 -> VCO 1 PM)"
p9 write preset "Tutorial 8"
p9 write view "tab Schematic"; shot lesson8-schematic.png
p9 write view "edit VCO 1";    shot lesson8-popup.png "VCO 1" "edit VCO 1"   # Spec S6.35: the panel from the Schematic
p9 write view "edit none"

echo "Lesson 9: effects (ENSEMBLE Solina on)"
p9 write preset "Tutorial 9"
p9 write preset "ensemble Solina"
p9 write view "tab Effects";   shot lesson9-effects.png COMB ENSEMBLE DELAY REVERB MAIN SYNTH
echo "Lesson 9: REVERB first, then COMB (the effects order), on the effects Schematic (S6.31)"
p9 write effects "reverb comb ensemble delay"
p9 write params/reverb/mix 0.25
p9 write params/comb/mix 0.3
shot lesson9-fxschematic.png fxschematic
p9 write effects "comb ensemble delay reverb"
echo "Sound routing (S5.33, S6.39), Lesson 9: Choir (aah) under the String section, split at C4"
p9 write preset "String section"
p9 write view "tab Sound routing"
p9 write layer "Choir (aah)"
p9 write params/layer/mode "Split low"
shot lesson9-layer.png routing
p9 write layer off
p9 write params/layer/mode Layer

echo "Panel gradient (Menu > Theme > Panel gradient, S6.30), Lesson 1"
p9 write preset "String section"
p9 write view "tab Synth"
p9 write view "gradient on";   shot lesson1-gradient.png KEYS "LFO 1" NOISE "VCO 1"
p9 write view "gradient off"

echo "Hide unused (S6.33), Lesson 1: the Lesson 1 sound"
p9 write preset "Tutorial 1"
p9 write view "unused hide";   shot lesson1-hide.png
p9 write view "unused show"

echo "View size (S6.34), Lesson 1: Compact H"
p9 write view "compact h";     shot lesson1-compact-h.png
p9 write view "compact off"
echo "SINES (S5.34), Lesson 2: Church organ"
p9 write preset "Church organ"
p9 write view "tab Synth"
p9 write view "scroll 0 600"                           # the 4th row
shot lesson2-sines.png SINES "SEQ"
p9 write view "scroll 0 0"
echo "SEQ (S5.35): the Acid line pattern, running"
p9 write preset "Default"
p9 write preset "seq Acid line"
p9 write view "tab Synth"
p9 write view "scroll 0 600"
p9 write seq run
sleep 0.6
shot lesson4-seq.png SEQ
p9 write seq stop
p9 write view "scroll 0 0"
echo "SEQ 2 (S5.36): Bass line on SEQ, Arp up on SEQ 2 at 1/8, side by side"
p9 write preset "Default"
p9 write preset "seq Bass line"
p9 write preset "seq2 Arp up"
p9 write params/seq2/on On
p9 write params/seq2/rate 1/8
p9 write view "tab Synth"
p9 write view "scroll 0 900"
p9 write seq run
sleep 0.6
shot lesson4-seq2.png "SEQ 2"
p9 write seq stop
p9 write params/seq2/on Off
p9 write view "scroll 0 0"
echo "PLAYER (S5.37): a small tune written here, Music box, playing"
mkdir -p "$work/home/Documents/LMW-Synth MIDI"
python3 -I - "$work/home/Documents/LMW-Synth MIDI/Little tune.mid" <<'PY'
import struct, sys
notes = [72, 76, 79, 84, 79, 76, 72, 67, 72, 76, 79, 76, 74, 71, 67, 72]
body = b""
for n in notes:
    body += b"\x00\x90" + bytes([n, 90]) + b"\x81\x70\x80" + bytes([n, 0])   # an eighth note (240 ticks)
body += b"\x00\xff\x2f\x00"
open(sys.argv[1], "wb").write(b"MThd" + struct.pack(">IHHH", 6, 0, 1, 480) + b"MTrk" + struct.pack(">I", len(body)) + body)
PY
p9 write preset "Music box"
p9 write player "load $work/home/Documents/LMW-Synth MIDI/Little tune.mid"
p9 write view "tab Synth"
p9 write view "scroll 0 900"
p9 write player play
sleep 1.2
shot lesson4-player.png PLAYER
p9 write player stop
echo "PLAYER records (S5.45): Rec, a few notes, the bar says Recording"
p9 write player record
for n in 72 76 79; do printf 'on %s 90\n' "$n" | p9 write keys; sleep 0.3; printf 'off %s\n' "$n" | p9 write keys; done
sleep 1.2
shot lesson4-record.png PLAYER
p9 write player stop
p9 write player "load $work/home/Documents/LMW-Synth MIDI/Little tune.mid"   # the take not kept
p9 write view "scroll 0 0"
echo "ADDITIVE (S5.44): the Additive tab with Recorder (additive)"
p9 write preset "Recorder (additive)"
p9 write view "tab Additive"
shot lesson2-additive.png
p9 write view "tab Synth"
echo "RESONATOR (S5.38): Marimba (resonator)"
p9 write preset "Marimba (resonator)"
p9 write view "tab Synth"
p9 write view "scroll 0 600"
shot lesson8-resonator.png RESONATOR
echo "OPERATOR (S5.48): DX piano"
p9 write preset "DX piano"
p9 write view "tab Synth"; p9 write view "scroll 0 600"
shot lesson8-operator.png OPERATOR
p9 write view "scroll 0 0"
p9 write view "scroll 0 0"
echo "DRUMS (S5.39): Rock on the Drums tab, running (S5.41: their own Run, SEQ stays stopped)"
p9 write preset "Default"
p9 write preset "drums Rock"
p9 write view "tab Drums"
p9 write drums run
sleep 1.0
shot drums.png drums
p9 write drums stop
p9 write view "tab Synth"
echo "STEPS (S5.49, Phase 102): the Steps tab running, Lesson 4"
p9 write preset "Default"
p9 write steps "$steps_demo"
p9 write view "tab Steps"
p9 write steps run
sleep 1.0
shot lesson4-steps.png steps
p9 write steps stop
p9 write steps clear
echo "STEPS step record (S5.49, Phase 103): Walking bass, track 2 armed, two notes and a chord played in"
p9 write preset "steps Walking bass"
p9 write steps "record 2"
for k in "on 67" "off 67" "on 69" "off 69" "on 60
on 64
on 67" "off 60
off 64
off 67"; do p9 write keys "$k"; sleep 0.2; done
shot lesson4-steprec.png steps
p9 write steps "record off"
echo "STEPS live record (S5.49, Phase 104): Berlin school running, track 1 recording live, two notes played in"
p9 write preset "steps Berlin school"
p9 write steps run
sleep 0.5                                               # running before the keys (a key before the first block is not stamped)
p9 write steps "record 1"
for k in "on 67" "off 67" "on 70" "off 70"; do p9 write keys "$k"; sleep 0.3; done
sleep 0.5
shot lesson4-steplive.png steps
p9 write steps stop
p9 write steps "record off"
p9 write steps clear
p9 write view "tab Synth"
echo "Session replay (S7.19 AE-AH), Lesson 10 step 6: a short session, replayed and paused halfway"
p9 write preset "Default"
p9 write view "tab Synth"
p9 write session on; sleep 1.5
p9 write params/vco1/tune 5; sleep 1.5
p9 write preset "String section"; sleep 1.5
p9 write params/vco1/tune -3; sleep 1.5
p9 write session flush; p9 write session off
session=$(ls "$work/home/Documents/LMW-Synth Sessions/"*.lmwsession* | head -1)
p9 write session "replay $session"; sleep 0.5
p9 write session pause
p9 write session "seek 0:02"; sleep 0.5
shot lesson10-replay.png replay
p9 write view "pointer away"; p9 write view "focus none"; sleep 0.5
p9 cat snapshot > "$work/full.png"
box=$(p9 cat view | awk '$1 == "size" { w = $2 } $1 == "area" && $6 == "session" { x = ($2 > 8 ? $2 - 8 : 0); printf "%dx%d+%d+0", w - x, $3 + $5 + 8, x }')
[ -n "$box" ] || { echo "pictures.sh: no Session button"; exit 1; }
convert "$work/full.png" -crop "$box" +repage "$out/lesson10-lamp.png"
echo "  $out/lesson10-lamp.png"
p9 write session exit
p9 write preset "Default"
echo "done"
