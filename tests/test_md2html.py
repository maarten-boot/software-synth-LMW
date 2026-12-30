#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
# T-S9.8-html: scripts/md2html.py writes README.html, Tutorial.html, THIRD_PARTY.html and the images;
# every page is well-formed (tags close in order), black on white, has no Markdown marks left (**, ```,
# "## "), its images exist, local links between the pages point to the HTML copies (links to GitHub may name .md pages), and the tutorial keeps its
# 12 lessons as numbered lists that continue across images and code blocks (Lesson 6 has 7 steps since S5.47).
# Usage: test_md2html.py <scratch folder>
import os
import re
import subprocess
import sys
from html.parser import HTMLParser

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
failures = 0


def check(ok, what):
    global failures
    if not ok:
        failures += 1
        print("FAIL:", what)


class Nesting(HTMLParser):
    VOID = {"img", "br", "hr", "meta"}

    def __init__(self):
        super().__init__()
        self.stack, self.errors, self.images, self.links = [], 0, [], []

    def handle_starttag(self, tag, attrs):
        a = dict(attrs)
        if tag == "img":
            self.images.append(a.get("src", ""))
        if tag == "a":
            self.links.append(a.get("href", ""))
        if tag not in self.VOID:
            self.stack.append(tag)

    def handle_endtag(self, tag):
        if self.stack and self.stack[-1] == tag:
            self.stack.pop()
        else:
            self.errors += 1


out = sys.argv[1]
subprocess.run([sys.executable, "-I", os.path.join(ROOT, "scripts", "md2html.py"), out], check=True)
for name in ("README.html", "Tutorial.html", "THIRD_PARTY.html", "Terms.html", "Modules.html",
             "Instruments.html"):   # Modules: S7.18; Instruments: S7.21 B
    path = os.path.join(out, name)
    check(os.path.isfile(path), name + " written")
    if not os.path.isfile(path):
        continue
    text = open(path, encoding="utf-8").read()
    p = Nesting()
    p.feed(text)
    check(p.errors == 0 and not p.stack, name + ": tags close in order")
    check("background: #ffffff; color: #000000" in text, name + ": black on white")
    body = re.sub(r"<pre>.*?</pre>|<code>.*?</code>", "", text, flags=re.S)
    check("**" not in body and "```" not in body and "\n## " not in body, name + ": no Markdown marks left")
    for src in p.images:
        check(os.path.isfile(os.path.join(out, src)), name + ": image " + src)
    for href in p.links:
        check(href.startswith("https://") or not href.endswith(".md"), name + ": local link to the HTML copy, not " + href)
readme = open(os.path.join(out, "README.html"), encoding="utf-8").read()
check('href="Tutorial.html"' in readme and 'src="images/synth.png"' in readme, "README links the tutorial and shows the Synth tab")
tutorial = open(os.path.join(out, "Tutorial.html"), encoding="utf-8").read()
# Spec S7.18: Modules.html — the pictures in images/modules/, the tables' line breaks, no table markers left.
modules = open(os.path.join(out, "Modules.html"), encoding="utf-8").read()
check('src="images/modules/vco.png"' in modules and "<td><code>vco1.fm</code><br><code>vco2.fm</code>" in modules,
      "Modules shows images/modules/ and the tables' line breaks")
check("modules:" not in modules and "&lt;br&gt;" not in modules, "Modules: no table markers or escaped <br> left")
check('href="Terms.html#vco"' in modules and 'href="Modules.html"' in readme, "Modules links Terms; README links Modules")
# Spec S7.10: Terms.html — an id per term, See also links to them, the tutorial and README link into it.
terms = open(os.path.join(out, "Terms.html"), encoding="utf-8").read()
ids = set(re.findall(r'<h3 id="([^"]+)">', terms))
check(len(ids) >= 70 and "cutoff" in ids and "normalled" in ids, "Terms.html: an id per term (%d)" % len(ids))
check(all(a in ids for a in re.findall(r'href="#([^"]+)"', terms)), "Terms.html: every See also link has its term")
check('href="Terms.html#cutoff"' in tutorial and 'href="Terms.html"' in tutorial, "the tutorial links its words to Terms.html")
check('href="Terms.html"' in readme, "README links the terms")
check(len(re.findall(r"<h2[^>]*>Lesson \d+ ", tutorial)) == 12, "tutorial: 12 lessons")   # headings have ids (S7.10)
lesson6 = tutorial[re.search(r"<h2[^>]*>Lesson 6 ", tutorial).start():re.search(r"<h2[^>]*>Lesson 7 ", tutorial).start()]
check(lesson6.count("<ol") == 1 and lesson6.count("<li>") == 7, "Lesson 6: one list with 7 steps (the image inside step 2)")
check("<pre><code>lmw9p unix!" in tutorial, "Lesson 11: the commands as a code block")
print("%d FAILED" % failures if failures else "T-S9.8-html: all passed")
sys.exit(1 if failures else 0)
