#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
"""LMW-Synth Python GUI (Spec S10.15): python3 tools/lmw-gui/lmw-gui.py [unix!<socket> | tcp!<host>!<port>]"""
import runpy
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
runpy.run_module("lmw_gui", run_name="__main__")
