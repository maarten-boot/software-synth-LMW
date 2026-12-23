#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
# Spec S7.18 (Phase 88): the settings and sockets tables of docs/Modules.md, generated from the app so they stay
# complete. No dependencies.
#
#   modules-doc.py fetch <lmw9p> <9P address>   read /modules, /info and /ports of a running LMW-Synth (Default
#                                               sound) into docs/modules.json
#   modules-doc.py write                        rewrite every table between "<!-- modules:<titles> begin -->" and
#                                               "<!-- modules:<titles> end -->" in docs/Modules.md from docs/modules.json
#   modules-doc.py check                        (ctest T-S7.18-modules) the tables equal what write would make, every
#                                               panel and view has a block, every parameter and socket is in a table,
#                                               every picture the document shows exists
#
# A block names one panel or view, or several of the same build ("VCO 1,VCO 2,VCO 3"): then one table, a row per
# setting with the ids of each. The text around the blocks (what a module is for, typical use, pictures) is written
# by hand; the "what it does" column is the control's tooltip, the "what it is for" column the socket's use text.
import json
import os
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DOC = os.path.join(ROOT, "docs", "Modules.md")
DATA = os.path.join(ROOT, "docs", "modules.json")
BLOCK = re.compile(r"<!-- modules:(.+?) begin -->\n(.*?)<!-- modules:\1 end -->", re.S)

UNITS = {"rad": "radians", "s": "seconds", "ms": "ms", "Hz": "Hz", "st": "semitones", "ct": "cents", "oct": "octaves", "BPM": "BPM",
         "dB": "dB", "%": "%", "": ""}


def fetch(lmw9p, address):
    def cat(name):
        return subprocess.run([lmw9p, address, "cat", name], check=True, capture_output=True, text=True).stdout
    modules = json.loads(cat("modules"))
    info = json.loads(cat("info"))
    ports = {}
    for line in cat("ports").splitlines():
        f = line.split()
        if f[0] == "input":
            ports[f[3]] = {"dir": "in", "normal": f[1], "type": f[4]}
        elif f[0] == "output":
            ports[f[1]] = {"dir": "out", "type": f[2]}
    for p in modules["panels"]:            # the tooltips' hints on dragging are the same for every socket
        for s in p["sockets"]:
            s.pop("tip", None)
    data = {"panels": modules["panels"], "views": modules["views"], "info": info, "ports": ports}
    with open(DATA, "w", encoding="utf-8") as f:
        json.dump(data, f, indent=1, ensure_ascii=False)
        f.write("\n")
    print(f"modules-doc: {len(modules['panels'])} panels, {len(modules['views'])} views, {len(info)} parameters,"
          f" {len(ports)} sockets -> {os.path.relpath(DATA, ROOT)}")


def load():
    with open(DATA, encoding="utf-8") as f:
        return json.load(f)


def number(v):
    if abs(v - round(v)) < 1e-6:
        return str(int(round(v)))
    return f"{v:.3g}" if abs(v) < 10 else f"{v:.4g}"


def value_text(p, v):
    """A value as the document shows it (fractions 0-1 with unit % as percent)."""
    unit = p.get("unit", "")
    if p["kind"] == "choice":
        return str(v)
    if unit == "%":
        return number(v * 100) + " %"
    if unit == "s" and 0 < abs(v) < 1:
        return number(v * 1000) + " ms"
    u = UNITS.get(unit, unit)
    return number(v) + (" " + u if u else "")


def range_text(p):
    if p["kind"] == "choice":
        c = p["choices"]
        if len(c) > 12:
            return f"{len(c)} choices: {c[0]} … {c[-1]}"
        return " / ".join(c)
    lo, hi = p["min"], p["max"]
    if p["kind"] == "int":
        return f"{lo} to {hi}"
    unit = p.get("unit", "")
    if unit == "%":
        return f"{number(lo * 100)} to {number(hi * 100)} %"
    u = UNITS.get(unit, unit)
    return f"{number(lo)} to {number(hi)}" + (" " + u if u else "")


def clean_tip(t):
    lines = [x for x in t.split("\n") if not x.startswith("Scale:")]   # S6.17: the scale line under a fader's tip
    t = " ".join(x.strip() for x in lines if x.strip())
    t = re.sub(r"\b(Step|Sine|Track|input) 1\b", r"\1 n", t)
    return t.replace("|", "\\|")


def name_without_module(p):
    """The parameter's name without its module ("Drums Track 1 Tune" -> "Track 1 Tune"; "Glide mode" stays)."""
    words = p["name"].split()
    module = re.sub(r"\d+$", "", p["id"].split(".")[0])
    return " ".join(words[1:]) if len(words) > 1 and words[0].lower() == module else p["name"]


def family(pid):
    return re.sub(r"\d+$", "#", pid)


def default_text(params):
    """One default for a family of parameters: the most common, and the others named."""
    vals = [value_text(p, p["default"]) for p in params]
    common = max(vals, key=vals.count)                    # ties: the first (the same on every run)
    if len(set(vals)) == 1:
        return common
    others = [f"`{p['id']}` {v}" for p, v in zip(params, vals) if v != common]
    if len(others) > 3:                                   # each its own: all in order
        return ", ".join(vals)
    return common + " (" + ", ".join(others) + ")"


def ids_text(ids):
    if len(ids) == 1:
        return f"`{ids[0]}`"
    nums = [re.search(r"(\d+)$", i) for i in ids]
    if all(nums) and len({family(i) for i in ids}) == 1:
        return f"`{ids[0]}` … `{ids[-1]}`"
    return ", ".join(f"`{i}`" for i in ids)


def settings_rows(data, members):
    """Rows (label, ids per member, range, default, tip): one per setting family, in the panel's column order."""
    info = {p["id"]: p for p in data["info"]}
    rows, index = [], {}
    for m, item in enumerate(members):
        for s in item["settings"]:
            pid = s["id"]
            p = info[pid]
            fam = family(pid)
            label = s["label"] or name_without_module(p)
            if fam != pid:                                # the member's own number: "Step 3" -> "Step n", "Level 3" -> "Level"
                n = re.search(r"(\d+)$", pid).group(1)
                label = re.sub(rf"\s*\b{n}$", "", label).strip() or label
                label = re.sub(rf"\b{n}\b", "n", label)
            # one row per family (any member of the block, any module prefix: sines / sines2 / sines3)
            key = re.sub(r"^[a-z]+\d*\.", "", fam) if fam != pid else (label, re.sub(r"^[a-z]+\d*\.", "", pid))
            if key not in index:
                index[key] = len(rows)
                rows.append({"label": label, "last": label, "ids": [[] for _ in members], "params": [],
                             "tips": [None for _ in members]})
            r = rows[index[key]]
            if r["tips"][m] is None:
                r["tips"][m] = clean_tip(s["tip"])
            if fam != pid and r["params"] and family(r["params"][0]["id"]) == fam:
                r["last"] = label
            r["ids"][m].append(pid)
            r["params"].append(p)
    out = []
    for r in rows:
        first = r["params"][0]
        rng = range_text(first)
        last = r["params"][-1]
        if first["kind"] == last["kind"] == "choice" and len(first["choices"]) != len(last["choices"]):   # FM 6 routes
            rng = f"{len(first['choices'])} to {len(last['choices'])} choices: {last['choices'][0]} … {last['choices'][-1]}"
        fams = {}                                         # the ids by family, in order: one "a … b" each
        for ids in r["ids"]:
            for i in ids:
                fams.setdefault(family(i), []).append(i)
        idcol = "<br>".join(ids_text(f) for f in fams.values())
        label = r["label"] if r["last"] == r["label"] else f"{r['label']} … {r['last']}"
        tips = [(members[k]["title"], t) for k, t in enumerate(r["tips"]) if t]
        if len({t for _, t in tips}) > 1:                 # the members say different things: each named
            tip = "<br>".join(f"*{title}*: {t}" for title, t in tips)
        else:
            tip = tips[0][1] if tips else "—"
        out.append(f"| {label} | {idcol} | {rng} | {default_text(r['params'])} | {tip} |")
    return out


def type_text(t):
    return {"audio": "audio", "cv": "CV", "gate": "gate", "cv+audio": "CV, also audio"}.get(t, t)


def sockets_rows(data, members):
    ports = data["ports"]
    normalled_to = {}
    for name, p in ports.items():
        if p["dir"] == "in" and p["normal"] != "none":
            for src in p["normal"].split("+"):
                normalled_to.setdefault(src.split("@")[0], []).append(name)
    rows, index = [], {}
    for m, item in enumerate(members):
        for s in item.get("sockets", []):
            short = re.sub(r"^[a-z]+\d*\.", "", s["name"])
            key = (s["dir"], short)
            if key not in index:
                index[key] = len(rows)
                rows.append({"dir": s["dir"], "names": [], "use": s["use"], "type": ports[s["name"]]["type"], "normal": []})
            r = rows[index[key]]
            r["names"].append(s["name"])
            p = ports[s["name"]]
            if s["dir"] == "in":
                r["normal"].append("—" if p["normal"] == "none" else "from " + p["normal"].replace("+", " + "))
            else:
                to = normalled_to.get(s["name"], [])
                r["normal"].append("to " + ", ".join(to) if to else "—")
    out = []
    for r in rows:
        normal = r["normal"][0] if len(set(r["normal"])) == 1 else "<br>".join(r["normal"])
        names = "<br>".join(f"`{n}`" for n in r["names"])
        out.append(f"| {names} | {'in' if r['dir'] == 'in' else 'out'} | {type_text(r['type'])} | {normal} |"
                   f" {r['use'].replace('|', chr(92) + '|')} |")
    return out


def render(data, titles):
    by_title = {p["title"]: p for p in data["panels"]}
    by_title.update({v["title"]: v for v in data["views"]})
    members = [by_title[t] for t in titles]
    text = ""
    srows = settings_rows(data, members)
    if srows:
        text += "| Setting | Parameter | Range | Default | What it does |\n|---|---|---|---|---|\n" + "\n".join(srows) + "\n"
    krows = sockets_rows(data, members)
    if krows:
        text += ("\n" if text else "") + "| Socket | In / out | Type | Normally | What it is for |\n|---|---|---|---|---|\n" \
                + "\n".join(krows) + "\n"
    return text or "(no settings, no sockets)\n"


def blocks(doc):
    return [(m.group(1), m.group(2), m) for m in BLOCK.finditer(doc)]


def write():
    data = load()
    with open(DOC, encoding="utf-8") as f:
        doc = f.read()
    known = {p["title"] for p in data["panels"]} | {v["title"] for v in data["views"]}

    def repl(m):
        titles = [t.strip() for t in m.group(1).split(",")]
        bad = [t for t in titles if t not in known]
        if bad:
            sys.exit(f"modules-doc: no panel or view named {bad}")
        return f"<!-- modules:{m.group(1)} begin -->\n{render(data, titles)}<!-- modules:{m.group(1)} end -->"
    new = BLOCK.sub(repl, doc)
    if new != doc:
        with open(DOC, "w", encoding="utf-8") as f:
            f.write(new)
    print("modules-doc: tables written" if new != doc else "modules-doc: tables unchanged")


def check():
    data = load()
    with open(DOC, encoding="utf-8") as f:
        doc = f.read()
    fails = []
    known = {p["title"] for p in data["panels"]} | {v["title"] for v in data["views"]}
    covered_titles, in_tables = set(), set()
    for name, body, _ in blocks(doc):
        titles = [t.strip() for t in name.split(",")]
        bad = [t for t in titles if t not in known]
        if bad:
            fails.append(f"block names no panel or view: {bad}")
            continue
        covered_titles.update(titles)
        if body != render(data, titles):
            fails.append(f"table of '{name}' differs from docs/modules.json (run scripts/modules-doc.py write)")
        in_tables.update(re.findall(r"`([a-z0-9]+\.[a-z0-9]+)`", body))
    for t in sorted(known - covered_titles):
        fails.append(f"no table for '{t}'")
    # every parameter: listed by id or as the first / last of a "…" family
    expanded = set(in_tables)
    for body in (b for _, b, _ in blocks(doc)):
        for m in re.finditer(r"`([a-z0-9]+\.[a-z]+?)(\d+)` … `\1(\d+)`", body):
            for n in range(int(m.group(2)), int(m.group(3)) + 1):
                expanded.add(f"{m.group(1)}{n}")
    for p in data["info"]:
        if p["id"] not in expanded:
            fails.append(f"parameter {p['id']} is in no table")
    for name in data["ports"]:
        if name not in expanded:
            fails.append(f"socket {name} is in no table")
    for t in (s["tip"] for x in data["panels"] + data["views"] for s in x["settings"]):
        if not clean_tip(t):
            fails.append("a setting without a tooltip")
    for img in re.findall(r"!\[[^\]]*\]\(([^)]+)\)", doc):
        if not os.path.exists(os.path.join(os.path.dirname(DOC), img)):
            fails.append(f"picture missing: {img}")
    # links: Modules.md -> Terms.md#anchor, Terms.md -> Modules.md#anchor, Modules.md -> #anchor (as md2html.py)
    def anchors(path):
        with open(path, encoding="utf-8") as f:
            return {re.sub(r"[^a-z0-9]+", "-", re.sub(r"[*`]", "", m.group(1)).lower()).strip("-")
                    for m in re.finditer(r"^#{1,6}\s+(.*)$", f.read(), re.M)}
    terms_path = os.path.join(os.path.dirname(DOC), "Terms.md")
    terms_anchors, own = anchors(terms_path), anchors(DOC)
    for a in re.findall(r"\]\(Terms\.md#([^)]+)\)", doc):
        if a not in terms_anchors:
            fails.append(f"link to Terms.md#{a}: no such term")
    for a in re.findall(r"\]\(#([^)]+)\)", doc):
        if a not in own:
            fails.append(f"link to #{a}: no such heading")
    with open(terms_path, encoding="utf-8") as f:
        for a in re.findall(r"\]\(Modules\.md#([^)]+)\)", f.read()):
            if a not in own:
                fails.append(f"Terms.md links Modules.md#{a}: no such heading")
    for f_ in fails:
        print("FAIL", f_)
    print(f"modules-doc check: {len(covered_titles)} panels / views, {len(data['info'])} parameters, "
          f"{len(data['ports'])} sockets, {len(fails)} fails")
    return 1 if fails else 0


if __name__ == "__main__":
    if len(sys.argv) == 4 and sys.argv[1] == "fetch":
        fetch(sys.argv[2], sys.argv[3])
    elif len(sys.argv) == 2 and sys.argv[1] == "write":
        write()
    elif len(sys.argv) == 2 and sys.argv[1] == "check":
        sys.exit(check())
    else:
        sys.exit(__doc__ or "usage: modules-doc.py fetch <lmw9p> <address> | write | check")
