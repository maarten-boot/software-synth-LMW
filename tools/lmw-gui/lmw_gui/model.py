# SPDX-License-Identifier: AGPL-3.0-or-later
"""The GUI's model without a window (Spec S10.15 C, G): /info, /patch, /cables, /presets parsing,
fader travel (as src/ui/FaderScale.h), the contrast rules (S6.2 / S6.3, as src/ui/Contrast.cpp)
and the config file (E)."""
from __future__ import annotations

import json
import math
import os
import sys
from dataclasses import dataclass, field
from pathlib import Path

# --- parameters ----------------------------------------------------------------------------------


@dataclass
class Param:
    id: str
    name: str
    kind: str                       # float, int, choice
    default: object = None
    min: float = 0.0
    max: float = 1.0
    unit: str = ""
    centre: float | None = None
    step: float | None = None
    scale: str = "lin"
    choices: list[str] = field(default_factory=list)

    @property
    def module(self) -> str:
        return self.id.split(".", 1)[0]

    @property
    def key(self) -> str:
        return self.id.split(".", 1)[1] if "." in self.id else self.id

    def to_travel(self, value: float) -> float:
        """Proportion of travel 0..1 of a value (JUCE's skew for a centre)."""
        if self.kind == "choice":
            return value / max(len(self.choices) - 1, 1)
        if self.max == self.min:
            return 0.0
        p = min(max((value - self.min) / (self.max - self.min), 0.0), 1.0)
        if self.centre is None or not (self.min < self.centre < self.max):
            return p
        skew = math.log(0.5) / math.log((self.centre - self.min) / (self.max - self.min))
        return p ** skew

    def from_travel(self, t: float) -> float:
        """The value at a proportion of travel (inverse of to_travel), on the step if there is one."""
        t = min(max(t, 0.0), 1.0)
        if self.kind == "choice":
            return float(round(t * max(len(self.choices) - 1, 0)))
        p = t
        if self.centre is not None and self.min < self.centre < self.max:
            skew = math.log(0.5) / math.log((self.centre - self.min) / (self.max - self.min))
            p = t ** (1.0 / skew)
        v = self.min + p * (self.max - self.min)
        if self.kind == "int":
            return float(round(v))
        if self.step:
            v = self.min + round((v - self.min) / self.step) * self.step
        return min(max(v, self.min), self.max)

    def text(self, value: float) -> str:
        """What to write to /params for a value."""
        if self.kind == "choice":
            i = int(round(value))
            return self.choices[min(max(i, 0), len(self.choices) - 1)]
        if self.kind == "int":
            return str(int(round(value)))
        return f"{value:.6g}"

    def value_of(self, text: str) -> float | None:
        """The number of a /params text (a choice's index); None if it is not one."""
        t = text.strip()
        if self.kind == "choice":
            low = [c.lower() for c in self.choices]
            return float(low.index(t.lower())) if t.lower() in low else None
        try:
            return float(t)
        except ValueError:
            return None


class Gesture:
    """Spec S10.16: a slider drag as one undo step on the synth. press() sends /gesture begin (once), release() first
    flushes the value still waiting (the caller's flush), then sends /gesture end."""

    def __init__(self, send):
        self.send = send                              # send(path, text), in order (the worker's queue)
        self.open = False

    def press(self):
        if not self.open:
            self.open = True
            self.send("/gesture", "begin")

    def release(self, flush=None):
        if flush:
            flush()
        if self.open:
            self.open = False
            self.send("/gesture", "end")


def parse_info(text: str) -> list[Param]:
    """/info (a JSON array) → parameters, in the synth's order."""
    out = []
    for o in json.loads(text):
        out.append(Param(id=o["id"], name=o.get("name", o["id"]), kind=o.get("kind", "float"),
                         default=o.get("default"), min=float(o.get("min", 0.0)), max=float(o.get("max", 1.0)),
                         unit=o.get("unit", ""), centre=o.get("centre"), step=o.get("step"),
                         scale=o.get("scale", "lin"), choices=list(o.get("choices", []))))
    return out


def group_by_module(params: list[Param]) -> dict[str, list[Param]]:
    """Parameters by their module (the id's prefix: vcf1, env2 …), in the synth's order."""
    groups: dict[str, list[Param]] = {}
    for p in params:
        groups.setdefault(p.module, []).append(p)
    return groups


@dataclass
class PatchState:
    name: str = ""
    values: dict[str, str] = field(default_factory=dict)      # id -> text
    cables: dict[str, str] = field(default_factory=dict)      # input -> pins


def parse_patch(text: str) -> PatchState:
    """/patch text (S7.1): name, [parameters] values (without the # comment), [cables]."""
    st, section = PatchState(), ""
    for raw in text.splitlines():
        line = raw.strip()
        if not line:
            continue
        if line.startswith("[") and line.endswith("]"):
            section = line[1:-1]
            continue
        if "=" not in line:
            continue
        key, value = (s.strip() for s in line.split("=", 1))
        if section == "" and key == "name":
            st.name = value
        elif section == "parameters":
            if "    #" in raw:
                value = raw.split("=", 1)[1].split("    #", 1)[0].strip()
            st.values[key] = value
        elif section == "cables":
            st.cables[key] = value
    return st


def parse_cables(text: str) -> dict[str, str]:
    """/cables "input=pins" lines → {input: pins}."""
    out = {}
    for line in text.splitlines():
        if "=" in line:
            k, v = line.split("=", 1)
            out[k.strip()] = v.strip()
    return out


@dataclass
class Presets:
    instruments: dict[str, list[str]] = field(default_factory=dict)   # family -> names ("" first: Default)
    modules: dict[str, list[str]] = field(default_factory=dict)       # module -> names
    drums: list[str] = field(default_factory=list)
    steps: list[str] = field(default_factory=list)                    # S5.49 103-G


def parse_presets(text: str) -> Presets:
    """/presets (S10.15): kind<TAB>group<TAB>name lines."""
    out = Presets()
    for line in text.splitlines():
        parts = line.split("\t")
        if len(parts) != 3 or not parts[2]:
            continue
        kind, group, name = parts
        if kind == "instrument":
            out.instruments.setdefault(group, []).append(name)
        elif kind == "module":
            out.modules.setdefault(group, []).append(name)
        elif kind == "drums":
            out.drums.append(name)
        elif kind == "steps":
            out.steps.append(name)
    return out


def parse_inputs(ports_text: str) -> list[str]:
    """/ports → the input names (for the cable editor)."""
    out = []
    for line in ports_text.splitlines():
        w = line.split()
        if len(w) >= 4 and w[0] == "input" and w[2] == "->":
            out.append(w[3])
    return out


def parse_outputs(ports_text: str) -> list[str]:
    out = []
    for line in ports_text.splitlines():
        w = line.split()
        if len(w) >= 2 and w[0] == "output":
            out.append(w[1])
    return out


# --- contrast (S6.2 / S6.3) ----------------------------------------------------------------------

PRESETS = {"AA": 4.5, "AAA": 7.0, "Max": 21.0}


def _channel(c: int) -> float:
    s = c / 255.0
    return s / 12.92 if s <= 0.04045 else ((s + 0.055) / 1.055) ** 2.4


def luminance(rgb: tuple[int, int, int]) -> float:
    r, g, b = (_channel(c) for c in rgb)
    return 0.2126 * r + 0.7152 * g + 0.0722 * b


def contrast(a: tuple[int, int, int], b: tuple[int, int, int]) -> float:
    la, lb = luminance(a), luminance(b)
    hi, lo = max(la, lb), min(la, lb)
    return (hi + 0.05) / (lo + 0.05)


def minimum_ratio(preset: str, custom: float = 4.5) -> float:
    if preset in PRESETS:
        return PRESETS[preset]
    return min(max(custom, 1.0), 21.0)


def enforce(fg: tuple[int, int, int], bg: tuple[int, int, int], ratio: float) -> tuple[int, int, int]:
    """fg unchanged if it meets the ratio on bg, else moved towards black or white until it does;
    21:1 gives pure black / white."""
    if ratio >= 21.0:
        return (0, 0, 0) if luminance(bg) > 0.5 else (255, 255, 255)
    if contrast(fg, bg) >= ratio:
        return fg
    target = (0, 0, 0) if contrast((0, 0, 0), bg) >= contrast((255, 255, 255), bg) else (255, 255, 255)
    lo, hi = 0.0, 1.0
    for _ in range(30):
        mid = (lo + hi) / 2
        c = tuple(round(f + (t - f) * mid) for f, t in zip(fg, target))
        if contrast(c, bg) >= ratio:
            hi = mid
        else:
            lo = mid
    return tuple(round(f + (t - f) * hi) for f, t in zip(fg, target))


def hex_rgb(h: str) -> tuple[int, int, int]:
    h = h.lstrip("#")
    return int(h[0:2], 16), int(h[2:4], 16), int(h[4:6], 16)


def rgb_hex(c: tuple[int, int, int]) -> str:
    return "#%02x%02x%02x" % c


# The GUI's colours: black on white; the others are checked against the background at the chosen ratio.
BASE = {"bg": "#ffffff", "fg": "#000000", "accent": "#0b5394", "dim": "#767676", "rec": "#b00020", "key": "#000000"}


def palette(preset: str, custom: float = 4.5) -> dict[str, str]:
    ratio = minimum_ratio(preset, custom)
    bg = hex_rgb(BASE["bg"])
    return {k: (v if k == "bg" else rgb_hex(enforce(hex_rgb(v), bg, ratio))) for k, v in BASE.items()}


# --- config (E) ----------------------------------------------------------------------------------

def config_path() -> Path:
    if sys.platform == "win32":
        return Path(os.environ.get("APPDATA", Path.home())) / "LMW-Synth" / "gui.json"
    if sys.platform == "darwin":
        return Path.home() / "Library" / "Application Support" / "LMW-Synth" / "gui.json"
    base = os.environ.get("XDG_CONFIG_HOME") or str(Path.home() / ".config")
    return Path(base) / "lmw-synth" / "gui.json"


DEFAULT_CONFIG = {"contrast": "AA", "custom_ratio": 4.5, "address": ""}


def load_config(path: Path | None = None) -> dict:
    cfg = dict(DEFAULT_CONFIG)
    try:
        data = json.loads((path or config_path()).read_text(encoding="utf-8"))
        if isinstance(data, dict):
            cfg.update({k: v for k, v in data.items() if k in DEFAULT_CONFIG})
    except (OSError, ValueError):
        pass
    if cfg["contrast"] not in ("AA", "AAA", "Max", "Custom"):
        cfg["contrast"] = "AA"
    try:
        cfg["custom_ratio"] = min(max(float(cfg["custom_ratio"]), 1.0), 21.0)
    except (TypeError, ValueError):
        cfg["custom_ratio"] = 4.5
    return cfg


def save_config(cfg: dict, path: Path | None = None) -> None:
    p = path or config_path()
    p.parent.mkdir(parents=True, exist_ok=True)
    p.write_text(json.dumps(cfg, indent=2) + "\n", encoding="utf-8")
