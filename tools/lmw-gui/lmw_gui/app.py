# SPDX-License-Identifier: AGPL-3.0-or-later
"""The window (Spec S10.15 A, C, E): Tkinter, a remote / editor of a running LMW-Synth over 9P."""
from __future__ import annotations

import queue
import threading
import time
import tkinter as tk
from tkinter import simpledialog, ttk

from . import model, ninep

POLL_S = 0.2            # /serial about 5 times a second
STATUS_S = 1.0          # /session, /seq, /player
KEYS_FROM, KEYS_TO = 48, 84     # C3 .. C6 on the small keyboard


class Worker(threading.Thread):
    """Owns the 9P client: every call runs here, so a slow answer (up to 5 s, S10.12) never blocks the window."""

    def __init__(self, address: str, results: queue.Queue):
        super().__init__(daemon=True)
        self.address, self.results = address, results
        self.jobs: queue.Queue = queue.Queue()
        self.stop = threading.Event()
        self.client: ninep.Client | None = None
        self.serial = None
        self.last_status = 0.0

    def submit(self, fn, done=None):
        self.jobs.put((fn, done))

    def post(self, kind, value):
        self.results.put((kind, value))

    def run(self):
        try:
            self.client = ninep.Client(self.address)
            info = model.parse_info(self.client.read_text("/info"))
            ports = self.client.read_text("/ports")
            try:
                presets = model.parse_presets(self.client.read_text("/presets"))
            except ninep.NinePError:
                presets = model.Presets()              # an older synth without /presets
            version = self.client.read_text("/version").strip()
            self.post("connected", (info, ports, presets, version))
        except (OSError, ninep.NinePError, ValueError) as e:
            self.post("failed", str(e))
            return
        while not self.stop.is_set():
            try:
                fn, done = self.jobs.get(timeout=POLL_S)
                try:
                    result, error = fn(self.client), None
                except ninep.NinePError as e:
                    result, error = None, str(e)
                if done:
                    self.post("done", (done, result, error))
                continue
            except queue.Empty:
                pass
            except OSError as e:
                self.post("failed", str(e))
                return
            try:
                serial = self.client.read_text("/serial").strip()
                if serial != self.serial:
                    self.serial = serial
                    self.post("patch", model.parse_patch(self.client.read_text("/patch")))
                if time.monotonic() - self.last_status >= STATUS_S:
                    self.last_status = time.monotonic()
                    status = {}
                    for f in ("session", "seq", "player"):
                        try:
                            status[f] = self.client.read_text("/" + f).strip()
                        except ninep.NinePError as e:
                            status[f] = str(e)
                    self.post("status", status)
            except (OSError, ninep.NinePError) as e:
                self.post("failed", str(e))
                return
        if self.client:
            self.client.close()


class App:
    def __init__(self, root: tk.Tk, address: str | None = None):
        self.root = root
        self.cfg = model.load_config()
        self.results: queue.Queue = queue.Queue()
        self.worker: Worker | None = None
        self.params: dict[str, model.Param] = {}
        self.groups: dict[str, list[model.Param]] = {}
        self.presets = model.Presets()
        self.state = model.PatchState()
        self.rows: dict[str, dict] = {}            # id -> widgets of the shown module
        self.touched: dict[str, float] = {}        # id -> time of the user's last change
        self.pending: dict[str, str] = {}          # id -> text waiting to be written (debounce)
        self.gesture = model.Gesture(lambda path, text: self.send(path, text))   # S10.16: a drag = one undo step
        self.inputs: list[str] = []
        self.outputs: list[str] = []
        self.held: set[int] = set()
        root.title("LMW-Synth (Python GUI)")
        root.geometry("1100x760")
        self.style = ttk.Style(root)
        if "clam" in self.style.theme_names():
            self.style.theme_use("clam")
        self.build()
        self.apply_colours()
        self.refresh_sockets()
        # the given address, else the newest synth (refresh_sockets), else the last one used (config)
        if address:
            self.address.set(address)
        elif not self.address.get() and self.cfg.get("address"):
            self.address.set(self.cfg["address"])
        if self.address.get():
            self.connect()
        root.after(50, self.drain)
        root.protocol("WM_DELETE_WINDOW", self.quit)

    # --- layout ----------------------------------------------------------------------------------
    def build(self):
        r = self.root
        menubar = tk.Menu(r)
        synth = tk.Menu(menubar, tearoff=False)
        synth.add_command(label="Connect", command=self.connect)
        synth.add_command(label="Disconnect", command=self.disconnect)
        synth.add_separator()
        synth.add_command(label="Quit", command=self.quit)
        menubar.add_cascade(label="Synth", menu=synth)
        view = tk.Menu(menubar, tearoff=False)
        self.contrast = tk.StringVar(value=self.cfg["contrast"])
        for name, text in (("AA", "AA (4.5:1)"), ("AAA", "AAA (7:1)"), ("Max", "Max (21:1)")):
            view.add_radiobutton(label="Contrast " + text, variable=self.contrast, value=name, command=self.contrast_changed)
        view.add_radiobutton(label="Contrast Custom...", variable=self.contrast, value="Custom", command=self.custom_contrast)
        menubar.add_cascade(label="View", menu=view)
        r.config(menu=menubar)
        self.menus = [menubar, synth, view]

        top = ttk.Frame(r, padding=4)
        top.pack(fill="x")
        ttk.Label(top, text="Synth").pack(side="left")
        self.address = tk.StringVar()
        self.socket_box = ttk.Combobox(top, textvariable=self.address, width=48)
        self.socket_box.pack(side="left", padx=4)
        ttk.Button(top, text="Refresh", command=self.refresh_sockets).pack(side="left")
        ttk.Button(top, text="Connect", command=self.connect).pack(side="left", padx=4)
        self.status = tk.StringVar(value="not connected")
        ttk.Label(top, textvariable=self.status).pack(side="left", padx=8)

        bar = ttk.Frame(r, padding=(4, 0))
        bar.pack(fill="x")
        self.instrument_button = ttk.Menubutton(bar, text="Presets")
        self.instrument_menu = tk.Menu(self.instrument_button, tearoff=False)
        self.instrument_button["menu"] = self.instrument_menu
        self.instrument_button.pack(side="left")
        self.patch_name = tk.StringVar()
        ttk.Label(bar, textvariable=self.patch_name, width=24).pack(side="left", padx=6)
        ttk.Button(bar, text="Undo", command=lambda: self.send("/undo", "1")).pack(side="left")
        ttk.Button(bar, text="Redo", command=lambda: self.send("/redo", "1")).pack(side="left", padx=(2, 10))
        ttk.Label(bar, text="SEQ").pack(side="left")
        ttk.Button(bar, text="Run / Stop", command=lambda: self.send("/seq", "toggle")).pack(side="left", padx=(2, 10))
        ttk.Label(bar, text="PLAYER").pack(side="left")
        ttk.Button(bar, text="Play", command=lambda: self.send("/player", "play")).pack(side="left", padx=2)
        ttk.Button(bar, text="Stop", command=lambda: self.send("/player", "stop")).pack(side="left", padx=(0, 10))
        bar2 = ttk.Frame(r, padding=(4, 2))
        bar2.pack(fill="x")
        self.session_button = ttk.Menubutton(bar2, text="Session")
        sm = tk.Menu(self.session_button, tearoff=False)
        sm.add_command(label="Record sessions on / off", command=self.toggle_record)
        sm.add_command(label="Replay this session", command=lambda: self.send("/session", "replay current"))
        sm.add_command(label="Replay last session", command=lambda: self.send("/session", "replay last"))
        sm.add_command(label="Exit replay", command=lambda: self.send("/session", "exit"))
        self.session_button["menu"] = sm
        self.menus.append(sm)
        self.session_button.pack(side="left")
        self.live = tk.StringVar()
        ttk.Label(bar2, textvariable=self.live).pack(side="left", padx=8)

        body = ttk.PanedWindow(r, orient="horizontal")
        body.pack(fill="both", expand=True, padx=4, pady=4)
        left = ttk.Frame(body)
        ttk.Label(left, text="Modules").pack(anchor="w")
        self.module_list = tk.Listbox(left, width=14, exportselection=False, highlightthickness=1)
        self.module_list.pack(fill="both", expand=True)
        self.module_list.bind("<<ListboxSelect>>", lambda e: self.show_module())
        body.add(left, weight=0)

        right = ttk.Frame(body)
        head = ttk.Frame(right)
        head.pack(fill="x")
        self.module_title = tk.StringVar()
        ttk.Label(head, textvariable=self.module_title, font=("TkDefaultFont", 11, "bold")).pack(side="left")
        self.module_preset_button = ttk.Menubutton(head, text="Module presets")
        self.module_preset_menu = tk.Menu(self.module_preset_button, tearoff=False)
        self.module_preset_button["menu"] = self.module_preset_menu
        self.module_preset_button.pack(side="left", padx=8)
        self.canvas = tk.Canvas(right, highlightthickness=0)
        scroll = ttk.Scrollbar(right, orient="vertical", command=self.canvas.yview)
        self.canvas.configure(yscrollcommand=scroll.set)
        scroll.pack(side="right", fill="y")
        self.canvas.pack(fill="both", expand=True)
        self.param_frame = ttk.Frame(self.canvas)
        self.canvas.create_window((0, 0), window=self.param_frame, anchor="nw")
        self.param_frame.bind("<Configure>", lambda e: self.canvas.configure(scrollregion=self.canvas.bbox("all")))
        self.canvas.bind_all("<MouseWheel>", lambda e: self.canvas.yview_scroll(-1 if e.delta > 0 else 1, "units"))
        self.canvas.bind_all("<Button-4>", lambda e: self.canvas.yview_scroll(-1, "units"))
        self.canvas.bind_all("<Button-5>", lambda e: self.canvas.yview_scroll(1, "units"))
        body.add(right, weight=1)

        cables = ttk.LabelFrame(r, text="Cables", padding=4)
        cables.pack(fill="x", padx=4)
        self.cable_list = tk.Listbox(cables, height=5, exportselection=False, highlightthickness=1)
        self.cable_list.grid(row=0, column=0, columnspan=6, sticky="ew")
        self.cable_list.bind("<<ListboxSelect>>", lambda e: self.cable_picked())
        cables.columnconfigure(3, weight=1)
        ttk.Label(cables, text="Input").grid(row=1, column=0, sticky="w")
        self.cable_input = ttk.Combobox(cables, width=18)
        self.cable_input.grid(row=1, column=1, padx=2)
        ttk.Label(cables, text="from (out@level+…)").grid(row=1, column=2)
        self.cable_pins = ttk.Combobox(cables)
        self.cable_pins.grid(row=1, column=3, sticky="ew", padx=2)
        ttk.Button(cables, text="Set", command=self.cable_set).grid(row=1, column=4)
        ttk.Button(cables, text="Remove", command=self.cable_remove).grid(row=1, column=5, padx=2)

        self.keys = tk.Canvas(r, height=64, highlightthickness=0)
        self.keys.pack(fill="x", padx=4, pady=4)
        self.keys.bind("<Configure>", lambda e: self.draw_keys())
        self.keys.bind("<ButtonPress-1>", self.key_down)
        self.keys.bind("<ButtonRelease-1>", self.key_up)

    # --- colours (S6.2 / S6.3) -------------------------------------------------------------------
    def apply_colours(self):
        c = model.palette(self.cfg["contrast"], self.cfg["custom_ratio"])
        self.colours = c
        s = self.style
        s.configure(".", background=c["bg"], foreground=c["fg"], fieldbackground=c["bg"], bordercolor=c["fg"],
                    lightcolor=c["bg"], darkcolor=c["bg"], troughcolor=c["bg"], selectbackground=c["accent"],
                    selectforeground=c["bg"], insertcolor=c["fg"], arrowcolor=c["fg"])
        s.map("TButton", background=[("active", c["bg"])], foreground=[("disabled", c["dim"])])
        s.map("TMenubutton", background=[("active", c["bg"])])
        s.configure("Horizontal.TScale", background=c["accent"], troughcolor=c["bg"], bordercolor=c["fg"])
        s.map("TCombobox", fieldbackground=[("readonly", c["bg"])], foreground=[("readonly", c["fg"])],
              selectbackground=[("readonly", c["bg"])], selectforeground=[("readonly", c["fg"])])
        self.root.configure(background=c["bg"])
        self.root.option_add("*TCombobox*Listbox.background", c["bg"])
        self.root.option_add("*TCombobox*Listbox.foreground", c["fg"])
        self.root.option_add("*TCombobox*Listbox.selectBackground", c["accent"])
        self.root.option_add("*TCombobox*Listbox.selectForeground", c["bg"])
        for m in self.menus + [self.instrument_menu, self.module_preset_menu]:
            m.configure(background=c["bg"], foreground=c["fg"], activebackground=c["accent"],
                        activeforeground=c["bg"], selectcolor=c["fg"])
        for lb in (self.module_list, self.cable_list):
            lb.configure(background=c["bg"], foreground=c["fg"], selectbackground=c["accent"],
                         selectforeground=c["bg"], highlightcolor=c["fg"], highlightbackground=c["dim"])
        self.canvas.configure(background=c["bg"])
        self.keys.configure(background=c["bg"])
        self.draw_keys()

    def contrast_changed(self):
        self.cfg["contrast"] = self.contrast.get()
        self.save()
        self.apply_colours()

    def custom_contrast(self):
        v = simpledialog.askfloat("Contrast", "Minimum contrast ratio (1 to 21):", initialvalue=self.cfg["custom_ratio"],
                                  minvalue=1.0, maxvalue=21.0, parent=self.root)
        if v is not None:
            self.cfg["custom_ratio"] = v
        self.contrast_changed()

    def save(self):
        try:
            model.save_config(self.cfg)
        except OSError as e:
            self.status.set(f"config not saved: {e}")

    # --- connection ------------------------------------------------------------------------------
    def refresh_sockets(self):
        found = ninep.find_sockets()
        self.socket_box["values"] = found
        if found and not self.address.get():
            self.address.set(found[0])

    def connect(self):
        self.disconnect()
        a = self.address.get().strip()
        if not a:
            self.refresh_sockets()
            a = self.address.get().strip()
        if not a:
            self.status.set("no synth found: start LMW-Synth, or give unix!<socket> / tcp!<host>!<port>")
            return
        self.status.set("connecting …")
        self.worker = Worker(a, self.results)
        self.worker.start()

    def disconnect(self):
        if self.worker:
            self.worker.stop.set()
            self.worker = None
            self.status.set("not connected")

    def quit(self):
        self.release_all()
        self.disconnect()
        self.root.destroy()

    def send(self, path: str, text: str, then=None):
        if not self.worker:
            self.status.set("not connected")
            return

        def done(result, error):
            if error:
                self.status.set(f"{path}: {error}")
            elif then:
                then(result)
        self.worker.submit(lambda c: c.write(path, text), done)

    # --- results from the worker -----------------------------------------------------------------
    def drain(self):
        try:
            while True:
                kind, value = self.results.get_nowait()
                if kind == "connected":
                    self.connected(*value)
                elif kind == "failed":
                    self.status.set(f"not connected: {value}")
                    self.worker = None
                elif kind == "patch":
                    self.patch_changed(value)
                elif kind == "status":
                    s = value
                    self.live.set(f"SEQ {s['seq'].splitlines()[0] if s['seq'] else ''} · PLAYER {s['player']} · "
                                  f"Session {s['session'].splitlines()[0] if s['session'] else ''}")
                elif kind == "done":
                    done, result, error = value
                    done(result, error)
        except queue.Empty:
            pass
        self.root.after(50, self.drain)

    def connected(self, info, ports, presets, version):
        self.params = {p.id: p for p in info}
        self.groups = model.group_by_module(info)
        self.presets = presets
        self.inputs = model.parse_inputs(ports)
        self.outputs = model.parse_outputs(ports)
        self.cable_input["values"] = self.inputs
        self.cable_pins["values"] = self.outputs
        self.status.set(f"connected: LMW-Synth {version}")
        self.cfg["address"] = self.address.get().strip()
        self.save()
        self.module_list.delete(0, "end")
        for m in self.groups:
            self.module_list.insert("end", m)
        self.build_instrument_menu()
        if self.groups:
            self.module_list.selection_set(0)
            self.show_module()

    def build_instrument_menu(self):
        m = self.instrument_menu
        m.delete(0, "end")
        for family, names in self.presets.instruments.items():
            if not family:
                for n in names:
                    m.add_command(label=n, command=lambda n=n: self.send("/preset", n))
                continue
            sub = tk.Menu(m, tearoff=False)
            for n in names:
                sub.add_command(label=n, command=lambda n=n: self.send("/preset", n))
            m.add_cascade(label=family, menu=sub)
            self.menus.append(sub)
        if self.presets.drums:
            sub = tk.Menu(m, tearoff=False)
            for n in self.presets.drums:
                sub.add_command(label=n, command=lambda n=n: self.send("/preset", "drums " + n))
            m.add_cascade(label="Drum rhythms", menu=sub)
            self.menus.append(sub)
        if self.presets.steps:
            sub = tk.Menu(m, tearoff=False)
            for n in self.presets.steps:
                sub.add_command(label=n, command=lambda n=n: self.send("/preset", "steps " + n))
            m.add_cascade(label="Steps patterns", menu=sub)
            self.menus.append(sub)
        self.apply_colours()

    # --- parameters ------------------------------------------------------------------------------
    def show_module(self):
        sel = self.module_list.curselection()
        if not sel:
            return
        module = self.module_list.get(sel[0])
        self.module_title.set(module)
        for w in self.param_frame.winfo_children():
            w.destroy()
        self.rows = {}
        pm = self.module_preset_menu
        pm.delete(0, "end")
        names = self.presets.modules.get(module, [])
        for n in names:
            pm.add_command(label=n, command=lambda n=n: self.send("/preset", f"{module} {n}"))
        self.module_preset_button.state(["!disabled"] if names else ["disabled"])
        for i, p in enumerate(self.groups.get(module, [])):
            ttk.Label(self.param_frame, text=p.name, width=26, anchor="w").grid(row=i, column=0, sticky="w", padx=2, pady=1)
            row = {"param": p}
            if p.kind == "choice":
                box = ttk.Combobox(self.param_frame, values=p.choices, state="readonly", width=24)
                box.grid(row=i, column=1, sticky="w")
                box.bind("<<ComboboxSelected>>", lambda e, p=p, b=box: self.write_param(p, b.get()))
                row["box"] = box
            else:
                var = tk.DoubleVar()
                scale = ttk.Scale(self.param_frame, from_=0.0, to=1.0, variable=var, length=280,
                                  command=lambda v, p=p: self.slid(p, float(v)))
                scale.grid(row=i, column=1, sticky="w")
                # S10.16: press / release around a drag (the widget binding runs before the Scale's own)
                scale.bind("<ButtonPress-1>", lambda e: self.gesture.press())
                scale.bind("<ButtonRelease-1>", lambda e, p=p: self.gesture.release(lambda: self.flush(p)))
                text = tk.StringVar()
                entry = ttk.Entry(self.param_frame, textvariable=text, width=12)
                entry.grid(row=i, column=2, sticky="w", padx=4)
                entry.bind("<Return>", lambda e, p=p, t=text: self.write_param(p, t.get()))
                # "%" parameters hold 0..1 (as /params): say so instead of a "%" that does not match the number
                ttk.Label(self.param_frame, text="0..1" if p.unit == "%" else p.unit).grid(row=i, column=3, sticky="w")
                row.update(var=var, text=text, scale=scale)
            self.rows[p.id] = row
        self.canvas.yview_moveto(0)
        self.fill_rows(force=True)

    def fill_rows(self, force=False):
        now = time.monotonic()
        for pid, row in self.rows.items():
            if not force and now - self.touched.get(pid, 0) < 0.6:
                continue                                  # the user is moving it: no jumping back
            text = self.state.values.get(pid)
            if text is None:
                continue
            p = row["param"]
            if "box" in row:
                v = p.value_of(text)
                row["box"].set(p.choices[int(v)] if v is not None else text)
            else:
                row["text"].set(text)
                v = p.value_of(text)
                if v is not None:
                    row["var"].set(p.to_travel(v))

    def slid(self, p: model.Param, travel: float):
        value = p.from_travel(travel)
        text = p.text(value)
        row = self.rows.get(p.id)
        if row and "text" in row:
            row["text"].set(text)
        self.touched[p.id] = time.monotonic()
        first = p.id not in self.pending
        self.pending[p.id] = text
        if first:
            self.root.after(60, lambda: self.flush(p))

    def flush(self, p: model.Param):
        text = self.pending.pop(p.id, None)
        if text is not None:
            self.write_param(p, text)

    def write_param(self, p: model.Param, text: str):
        self.touched[p.id] = time.monotonic()
        self.send("/params/" + p.id.replace(".", "/"), text)

    def patch_changed(self, st: model.PatchState):
        self.state = st
        self.patch_name.set(st.name)
        self.fill_rows()
        sel = self.cable_list.curselection()
        self.cable_list.delete(0, "end")
        for k, v in st.cables.items():
            self.cable_list.insert("end", f"{k} = {v}")
        if sel and sel[0] < self.cable_list.size():
            self.cable_list.selection_set(sel[0])

    # --- cables ----------------------------------------------------------------------------------
    def cable_picked(self):
        sel = self.cable_list.curselection()
        if sel:
            k, v = (s.strip() for s in self.cable_list.get(sel[0]).split("=", 1))
            self.cable_input.set(k)
            self.cable_pins.set(v)

    def cable_set(self):
        i, pins = self.cable_input.get().strip(), self.cable_pins.get().strip()
        if i:
            self.send("/cables", f"{i}={pins}")

    def cable_remove(self):
        i = self.cable_input.get().strip()
        if i:
            self.send("/cables", f"{i}=")

    # --- keyboard --------------------------------------------------------------------------------
    @staticmethod
    def is_black(n: int) -> bool:
        return n % 12 in (1, 3, 6, 8, 10)

    def draw_keys(self):
        k = self.keys
        k.delete("all")
        c = getattr(self, "colours", model.BASE)
        whites = [n for n in range(KEYS_FROM, KEYS_TO + 1) if not self.is_black(n)]
        w = max(k.winfo_width(), 200) / len(whites)
        h = max(k.winfo_height(), 40)
        self.key_boxes = []
        x = {}
        for i, n in enumerate(whites):
            x[n] = i * w
            k.create_rectangle(i * w, 0, (i + 1) * w, h - 1, fill=c["fg"] if n in self.held else c["bg"], outline=c["fg"])
            self.key_boxes.append((n, i * w, 0, (i + 1) * w, h))
            if n % 12 == 0:
                k.create_text(i * w + w / 2, h - 10, text=f"C{n // 12 - 1}",
                              fill=c["bg"] if n in self.held else c["fg"])
        blacks = []
        for n in range(KEYS_FROM, KEYS_TO + 1):
            if self.is_black(n):
                bx = x[n - 1] + w * 0.65
                k.create_rectangle(bx, 0, bx + w * 0.7, h * 0.6, fill=c["dim"] if n in self.held else c["fg"], outline=c["fg"])
                blacks.append((n, bx, 0, bx + w * 0.7, h * 0.6))
        self.key_boxes = blacks + self.key_boxes          # black keys are on top

    def key_at(self, x, y):
        for n, x0, y0, x1, y1 in getattr(self, "key_boxes", []):
            if x0 <= x < x1 and y0 <= y < y1:
                return n
        return None

    def key_down(self, e):
        n = self.key_at(e.x, e.y)
        if n is not None:
            self.held.add(n)
            self.send("/keys", f"on {n} 100")
            self.draw_keys()

    def key_up(self, e):
        self.release_all()

    def release_all(self):
        if self.held and self.worker:
            self.send("/keys", "\n".join(f"off {n}" for n in sorted(self.held)))
        self.held.clear()
        self.draw_keys()

    # --- session ---------------------------------------------------------------------------------
    def toggle_record(self):
        if not self.worker:
            return

        def job(c):
            on = not c.read_text("/session").startswith("off")
            c.write("/session", "off" if on else "on")
        self.worker.submit(job, lambda r, e: e and self.status.set(f"/session: {e}"))


def run(address: str | None = None) -> int:
    try:
        root = tk.Tk()
    except tk.TclError as e:
        print(f"lmw-gui: no display ({e})")
        return 1
    App(root, address)
    root.mainloop()
    return 0


__all__ = ["App", "run"]
