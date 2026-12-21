# SPDX-License-Identifier: AGPL-3.0-or-later
"""T-S10.15-py9p: the Python GUI's 9P client and model, without a window (Spec S10.15 G).
Run: python3 -I tests/python/test_lmw_gui.py"""
import os
import socket
import struct
import sys
import tempfile
import threading
import unittest
from pathlib import Path

if sys.version_info < (3, 11):                     # Spec S10.15 F
    print("skipped: the Python GUI needs Python 3.11 or newer")
    sys.exit(0)
sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools" / "lmw-gui"))
from lmw_gui import model, ninep  # noqa: E402

INFO = """[
 {"id": "vcf1.cutoff", "name": "VCF 1 Cutoff", "kind": "float", "min": 20, "max": 20000, "default": 2000, "unit": "Hz", "centre": 1000, "scale": "log"},
 {"id": "vcf1.type", "name": "VCF 1 Type", "kind": "choice", "choices": ["Lowpass", "Bandpass", "Highpass"], "default": "Lowpass"},
 {"id": "seq.length", "name": "SEQ Length", "kind": "int", "min": 1, "max": 16, "default": 16},
 {"id": "out.gain", "name": "Volume", "kind": "float", "min": 0, "max": 1, "default": 0.5, "unit": "", "step": 0.01, "scale": "lin"}
]
"""


class FakeServer(threading.Thread):
    """A small 9P2000 server: files are bytes; a write to "bad" answers an error; "late" fails on the clunk."""

    def __init__(self, path, files):
        super().__init__(daemon=True)
        self.files, self.written = files, {}
        self.listener = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
        self.listener.bind(path)
        self.listener.listen(1)

    def run(self):
        conn, _ = self.listener.accept()
        with conn:
            self.serve(conn)

    def serve(self, conn):
        fids, buf = {}, b""
        while True:
            got = ninep.split_message(buf)
            if got is None:
                chunk = conn.recv(65536)
                if not chunk:
                    return
                buf += chunk
                continue
            mtype, tag, body = got
            buf = buf[7 + len(body):]
            r = ninep.Reader(body)
            reply = None
            try:
                if mtype == ninep.Tversion:
                    reply = struct.pack("<I", min(r.u32(), 4096)) + ninep.pack_str("9P2000")
                elif mtype == ninep.Tattach:
                    fids[r.u32()] = ""
                    reply = b"\0" * 13
                elif mtype == ninep.Twalk:
                    fid, newfid, n = r.u32(), r.u32(), r.u16()
                    path = fids[fid]
                    names = [r.str() for _ in range(n)]
                    for i, name in enumerate(names):
                        p = (path + "/" + name).strip("/")
                        if p not in self.files and not any(k.startswith(p + "/") for k in self.files):
                            if i == 0:
                                raise KeyError("file not found")
                            reply = struct.pack("<H", i) + b"\0" * 13 * i
                            break
                        path = p
                    if reply is None:
                        fids[newfid] = path
                        reply = struct.pack("<H", n) + b"\0" * 13 * n
                elif mtype == ninep.Topen:
                    fid = r.u32()
                    if fids[fid] not in self.files:
                        raise KeyError("is a directory")
                    reply = b"\0" * 13 + struct.pack("<I", 0)
                elif mtype == ninep.Tread:
                    fid, off, count = r.u32(), r.u64(), r.u32()
                    data = self.files[fids[fid]][off:off + count]
                    reply = struct.pack("<I", len(data)) + data
                elif mtype == ninep.Twrite:
                    fid, off, count = r.u32(), r.u64(), r.u32()
                    data = r.take(count)
                    if fids[fid] == "bad":
                        raise KeyError("bad value")
                    self.written[fids[fid]] = self.written.get(fids[fid], b"")[:off] + data
                    reply = struct.pack("<I", count)
                elif mtype == ninep.Tclunk:
                    path = fids.pop(r.u32())
                    if path in self.written:
                        if path == "late":
                            raise KeyError("line 1: bad patch")
                        if path.startswith("params/"):
                            self.files[path] = self.written[path].strip() + b"\n"
                    reply = b""
            except KeyError as e:
                conn.sendall(ninep.message(ninep.Rerror, tag, ninep.pack_str(str(e).strip("'"))))
                continue
            conn.sendall(ninep.message(mtype + 1, tag, reply))


@unittest.skipUnless(hasattr(socket, "AF_UNIX"), "no Unix sockets in this Python (Windows)")
class ClientTest(unittest.TestCase):
    def setUp(self):
        self.dir = tempfile.TemporaryDirectory()
        self.path = os.path.join(self.dir.name, "1-1.sock")
        self.files = {"info": INFO.encode(), "params/vcf1/cutoff": b"2000\n", "big": bytes(range(256)) * 40,
                      "bad": b"", "late": b"", "version": b"1.17.0 test\n"}
        self.server = FakeServer(self.path, self.files)
        self.server.start()
        self.client = ninep.Client("unix!" + self.path)

    def tearDown(self):
        self.client.close()
        self.server.listener.close()
        self.dir.cleanup()

    def test_read_write(self):
        self.assertEqual(self.client.read_text("/version"), "1.17.0 test\n")
        self.client.write("/params/vcf1/cutoff", "1234")
        self.assertEqual(self.client.read_text("/params/vcf1/cutoff"), "1234\n")

    def test_big_read_in_parts(self):            # msize 4096: the 10 KiB file comes in 3 reads
        self.assertEqual(self.client.msize, 4096)
        self.assertEqual(self.client.read("/big"), self.files["big"])

    def test_big_write_in_parts(self):
        text = "x" * 9000
        self.files["notes"] = b""
        self.client.write("/notes", text)
        self.assertEqual(self.server.written["notes"], text.encode())

    def test_errors(self):
        with self.assertRaisesRegex(ninep.NinePError, "file not found"):
            self.client.read("/nothing")
        with self.assertRaisesRegex(ninep.NinePError, "bad value"):
            self.client.write("/bad", "x")
        with self.assertRaisesRegex(ninep.NinePError, "bad patch"):     # an error on the clunk (S10.11)
            self.client.write("/late", "x")
        self.assertEqual(self.client.read_text("/version"), "1.17.0 test\n")   # still usable

    def test_model_from_info(self):
        params = model.parse_info(self.client.read_text("/info"))
        self.assertEqual([p.id for p in params], ["vcf1.cutoff", "vcf1.type", "seq.length", "out.gain"])
        self.assertEqual(list(model.group_by_module(params)), ["vcf1", "seq", "out"])


class GestureTest(unittest.TestCase):              # T-S10.16-gesture: begin / end around a drag's writes, in order
    def test_order(self):
        sent = []
        g = model.Gesture(lambda path, text: sent.append((path, text)))
        g.press()
        g.press()                                     # a second press while open: no second begin
        sent.append(("/params/vcf1/cutoff", "500"))
        pending = ["900"]
        g.release(lambda: sent.append(("/params/vcf1/cutoff", pending.pop())))
        g.release()                                   # nothing open: nothing sent
        self.assertEqual(sent, [("/gesture", "begin"), ("/params/vcf1/cutoff", "500"),
                                ("/params/vcf1/cutoff", "900"), ("/gesture", "end")])


class EncodingTest(unittest.TestCase):
    def test_message(self):
        m = ninep.message(ninep.Tversion, ninep.NOTAG, struct.pack("<I", 8192) + ninep.pack_str("9P2000"))
        self.assertEqual(m, bytes.fromhex("13000000 64 ffff 00200000 0600") + b"9P2000")
        self.assertEqual(ninep.split_message(m[:10]), None)
        self.assertEqual(ninep.split_message(m + b"more")[0], ninep.Tversion)

    def test_addresses(self):
        self.assertEqual(ninep.parse_address("unix!/run/x.sock"), ("unix", "/run/x.sock"))
        self.assertEqual(ninep.parse_address("tcp!localhost!5640"), ("tcp", ("localhost", 5640)))
        self.assertEqual(ninep.parse_address("/run/x.sock"), ("unix", "/run/x.sock"))
        with self.assertRaises(ValueError):
            ninep.parse_address("tcp!host")

    def test_find_sockets_newest_first(self):
        with tempfile.TemporaryDirectory() as d:
            for i, n in enumerate(["1-1.sock", "2-1.sock", "notes.txt"]):
                p = Path(d) / n
                p.write_text("")
                os.utime(p, (1000 + i, 1000 + i))
            self.assertEqual(ninep.find_sockets(Path(d)), ["unix!" + str(Path(d) / "2-1.sock"), "unix!" + str(Path(d) / "1-1.sock")])


class ModelTest(unittest.TestCase):
    def setUp(self):
        self.p = {p.id: p for p in model.parse_info(INFO)}

    def test_travel(self):
        c = self.p["vcf1.cutoff"]
        self.assertAlmostEqual(c.to_travel(1000), 0.5)                 # the centre half way
        self.assertAlmostEqual(c.from_travel(0.5), 1000, places=6)
        self.assertAlmostEqual(c.from_travel(c.to_travel(5000)), 5000, places=6)
        self.assertEqual(c.text(1234.5678), "1234.57")
        g = self.p["out.gain"]
        self.assertAlmostEqual(g.from_travel(0.333), 0.33)             # on the step
        n = self.p["seq.length"]
        self.assertEqual(n.text(n.from_travel(0.5)), "8")              # 1 + 7.5 → 8 (round half to even)
        t = self.p["vcf1.type"]
        self.assertEqual(t.text(t.from_travel(1.0)), "Highpass")
        self.assertEqual(t.value_of("bandpass"), 1.0)
        self.assertIsNone(c.value_of("loud"))

    def test_patch(self):
        st = model.parse_patch("format = 1\nname = Warm Pad\n\n[parameters]\nvcf1.cutoff = 1200    # 1.20 kHz\n"
                               "vcf1.type = Lowpass\n\n[cables]\nvcf1.cutoff = env2.out@0.5+lfo1.out\n\n[notes]\nhi = there\n")
        self.assertEqual(st.name, "Warm Pad")
        self.assertEqual(st.values, {"vcf1.cutoff": "1200", "vcf1.type": "Lowpass"})
        self.assertEqual(st.cables, {"vcf1.cutoff": "env2.out@0.5+lfo1.out"})
        self.assertEqual(model.parse_cables("vcf1.cutoff=lfo1.out@0.25\n"), {"vcf1.cutoff": "lfo1.out@0.25"})

    def test_presets_and_ports(self):
        pr = model.parse_presets("instrument\t\tDefault\ninstrument\tKeys\tPiano\ninstrument\tOwn\tMine\n"
                                 "module\tvcf1\tDefault\nmodule\tvcf1\tWarm\ndrums\t\tRock\nbroken line\n")
        self.assertEqual(pr.instruments, {"": ["Default"], "Keys": ["Piano"], "Own": ["Mine"]})
        self.assertEqual(pr.modules, {"vcf1": ["Default", "Warm"]})
        self.assertEqual(pr.drums, ["Rock"])
        ports = "input  vco1.out -> mix.in1  audio\ninput  none -> vcf1.cutoff  cv\noutput env1.out  cv\n"
        self.assertEqual(model.parse_inputs(ports), ["mix.in1", "vcf1.cutoff"])
        self.assertEqual(model.parse_outputs(ports), ["env1.out"])

    def test_contrast(self):
        self.assertAlmostEqual(model.contrast((0, 0, 0), (255, 255, 255)), 21.0)
        for preset, ratio in (("AA", 4.5), ("AAA", 7.0), ("Max", 21.0)):
            pal = model.palette(preset)
            self.assertEqual(pal["bg"], "#ffffff")
            self.assertEqual(pal["fg"], "#000000")
            for k, v in pal.items():
                if k != "bg":
                    self.assertGreaterEqual(model.contrast(model.hex_rgb(v), (255, 255, 255)), ratio - 1e-9, (preset, k))
        self.assertEqual(model.palette("Max")["accent"], "#000000")
        self.assertEqual(model.palette("Custom", 2.0)["dim"], "#767676")  # already above a low custom ratio
        self.assertEqual(model.minimum_ratio("Custom", 40), 21.0)

    def test_config(self):
        with tempfile.TemporaryDirectory() as d:
            p = Path(d) / "x" / "gui.json"
            self.assertEqual(model.load_config(p), model.DEFAULT_CONFIG)          # none yet
            model.save_config({"contrast": "AAA", "custom_ratio": 9, "address": "unix!/s"}, p)
            self.assertEqual(model.load_config(p)["contrast"], "AAA")
            p.write_text('{"contrast": "Loud", "custom_ratio": "x"}')
            self.assertEqual(model.load_config(p)["contrast"], "AA")              # bad values: defaults
            self.assertEqual(model.load_config(p)["custom_ratio"], 4.5)


if __name__ == "__main__":
    unittest.main(verbosity=1)
