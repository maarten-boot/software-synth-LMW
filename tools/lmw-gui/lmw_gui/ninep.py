# SPDX-License-Identifier: AGPL-3.0-or-later
"""A small 9P2000 client (Spec S10.15 B): version, attach, walk, open, read, write, clunk, stat.

Standard library only. Unix socket ("unix!<path>" or a path) or TCP ("tcp!<host>!<port>").
Python has no AF_UNIX on Windows: there use TCP (ninep_tcp in the synth's config file, S10.4).
"""
from __future__ import annotations

import os
import socket
import struct
import sys
import threading
from pathlib import Path

# Message types (9P2000).
Tversion, Rversion = 100, 101
Tattach, Rattach = 104, 105
Rerror = 107
Twalk, Rwalk = 110, 111
Topen, Ropen = 112, 113
Tread, Rread = 116, 117
Twrite, Rwrite = 118, 119
Tclunk, Rclunk = 120, 121
Tstat, Rstat = 124, 125

NOTAG = 0xFFFF
NOFID = 0xFFFFFFFF
OREAD, OWRITE, OTRUNC = 0, 1, 0x10
IOHDR = 24          # size[4] type[1] tag[2] fid[4] offset[8] count[4] + 1 spare
MAX_WALK = 16


class NinePError(Exception):
    """An Rerror from the server, or a broken / wrong reply."""


# --- encoding (pure functions, unit-tested) -----------------------------------------------------

def pack_str(s: str) -> bytes:
    b = s.encode("utf-8")
    if len(b) > 0xFFFF:
        raise ValueError("string too long for 9P")
    return struct.pack("<H", len(b)) + b


def message(mtype: int, tag: int, body: bytes) -> bytes:
    return struct.pack("<IBH", 7 + len(body), mtype, tag) + body


class Reader:
    """Reads the fields of one message body."""

    def __init__(self, data: bytes):
        self.data, self.at = data, 0

    def take(self, n: int) -> bytes:
        if self.at + n > len(self.data):
            raise NinePError("short 9P message")
        b = self.data[self.at:self.at + n]
        self.at += n
        return b

    def u8(self) -> int: return self.take(1)[0]
    def u16(self) -> int: return struct.unpack("<H", self.take(2))[0]
    def u32(self) -> int: return struct.unpack("<I", self.take(4))[0]
    def u64(self) -> int: return struct.unpack("<Q", self.take(8))[0]
    def str(self) -> str: return self.take(self.u16()).decode("utf-8", "replace")


def split_message(buf: bytes) -> tuple[int, int, bytes] | None:
    """(type, tag, body) of the first whole message in buf, or None if not yet whole."""
    if len(buf) < 7:
        return None
    size, mtype, tag = struct.unpack("<IBH", buf[:7])
    if size < 7:
        raise NinePError("bad 9P size")
    if len(buf) < size:
        return None
    return mtype, tag, buf[7:size]


def parse_stat(r: Reader) -> dict:
    """One stat entry (as in a directory read or Rstat)."""
    size = r.u16()
    start = r.at
    r.u16(); r.u32()                       # type, dev
    qtype = r.u8(); r.u32(); r.u64()       # qid
    mode = r.u32(); r.u32(); r.u32()       # mode, atime, mtime
    length = r.u64()
    name = r.str(); r.str(); r.str(); r.str()
    r.at = start + size
    return {"name": name, "dir": bool(qtype & 0x80) or bool(mode & 0x80000000), "length": length}


def parse_address(address: str) -> tuple[str, object]:
    """("unix", path) or ("tcp", (host, port)) from unix!<path>, tcp!<host>!<port> or a bare path."""
    if address.startswith("tcp!"):
        parts = address.split("!")
        if len(parts) != 3 or not parts[2].isdigit():
            raise ValueError("tcp address: tcp!<host>!<port>")
        return "tcp", (parts[1], int(parts[2]))
    if address.startswith("unix!"):
        return "unix", address[5:]
    return "unix", address


def socket_directory() -> Path:
    """Where the synth puts its sockets (Spec S10.13, as src/ninep/Transport.cpp)."""
    if sys.platform == "win32":
        return Path(os.environ.get("TEMP", r"C:\Windows\Temp")) / "lmw-synth"
    if sys.platform == "darwin":
        return Path(os.environ.get("TMPDIR", "/tmp")) / "lmw-synth"
    runtime = os.environ.get("XDG_RUNTIME_DIR", "")
    return Path(runtime) / "lmw-synth" if runtime else Path("/tmp") / f"lmw-synth-{os.getuid()}"


def find_sockets(directory: Path | None = None) -> list[str]:
    """The synth sockets as unix!<path>, newest first."""
    d = directory or socket_directory()
    try:
        files = [p for p in d.iterdir() if p.name.endswith(".sock")]
    except OSError:
        return []
    files.sort(key=lambda p: p.stat().st_mtime if p.exists() else 0, reverse=True)
    return ["unix!" + str(p) for p in files]


# --- client --------------------------------------------------------------------------------------

class Client:
    """One 9P connection. Thread-safe: one call at a time (a lock)."""

    def __init__(self, address: str, timeout: float = 10.0):
        kind, where = parse_address(address)
        if kind == "unix":
            if not hasattr(socket, "AF_UNIX"):
                raise NinePError("no Unix sockets in this Python: use tcp!<host>!<port>")
            self.sock = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
        else:
            self.sock = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        self.sock.settimeout(timeout)
        try:
            self.sock.connect(where)
        except OSError:
            self.sock.close()
            raise
        self.address = address
        self.lock = threading.Lock()
        self.buf = b""
        self.tag = 0
        self.next_fid = 1
        self.msize = 8192
        rtype, body = self._call(Tversion, NOTAG, struct.pack("<I", 65536) + pack_str("9P2000"))
        r = Reader(body)
        self.msize = min(r.u32(), 65536)
        if r.str() != "9P2000":
            raise NinePError("server does not speak 9P2000")
        self._call(Tattach, self._tag(), struct.pack("<II", 0, NOFID) + pack_str("lmw-gui") + pack_str(""))

    def close(self) -> None:
        try:
            self.sock.close()
        except OSError:
            pass

    def __enter__(self): return self
    def __exit__(self, *exc): self.close()

    # one request, one reply
    def _tag(self) -> int:
        self.tag = (self.tag + 1) % 0xFFFF
        return self.tag

    def _call(self, mtype: int, tag: int, body: bytes) -> tuple[int, bytes]:
        self.sock.sendall(message(mtype, tag, body))
        while True:
            got = split_message(self.buf)
            if got is not None:
                rtype, rtag, rbody = got
                self.buf = self.buf[7 + len(rbody):]
                if rtag != tag:
                    continue                                   # an old reply (not expected): skip
                if rtype == Rerror:
                    raise NinePError(Reader(rbody).str())
                if rtype != mtype + 1:
                    raise NinePError(f"unexpected 9P reply {rtype} to {mtype}")
                return rtype, rbody
            chunk = self.sock.recv(65536)
            if not chunk:
                raise NinePError("connection closed")
            self.buf += chunk

    def _walk(self, path: str) -> int:
        names = [n for n in path.strip("/").split("/") if n]
        fid = self.next_fid
        self.next_fid += 1
        for i in range(0, max(len(names), 1), MAX_WALK):
            part = names[i:i + MAX_WALK]
            from_fid = 0 if i == 0 else fid
            body = struct.pack("<IIH", from_fid, fid, len(part)) + b"".join(pack_str(n) for n in part)
            _, rbody = self._call(Twalk, self._tag(), body)
            if Reader(rbody).u16() != len(part):
                if i > 0:
                    self._clunk(fid)
                raise NinePError(f"{path}: file not found")
        return fid

    def _clunk(self, fid: int) -> None:
        self._call(Tclunk, self._tag(), struct.pack("<I", fid))

    def _open(self, path: str, mode: int) -> int:
        fid = self._walk(path)
        try:
            self._call(Topen, self._tag(), struct.pack("<IB", fid, mode))
        except NinePError:
            self._clunk(fid)
            raise
        return fid

    def _read_all(self, fid: int) -> bytes:
        out, offset = b"", 0
        while True:
            _, body = self._call(Tread, self._tag(), struct.pack("<IQI", fid, offset, self.msize - IOHDR))
            r = Reader(body)
            data = r.take(r.u32())
            if not data:
                return out
            out += data
            offset += len(data)

    # public
    def read(self, path: str) -> bytes:
        with self.lock:
            fid = self._open(path, OREAD)
            try:
                return self._read_all(fid)
            finally:
                self._clunk(fid)

    def read_text(self, path: str) -> str:
        return self.read(path).decode("utf-8", "replace")

    def write(self, path: str, data: str | bytes) -> None:
        """Writes the text; an error (also one that comes on the clunk, S10.11) raises NinePError."""
        if isinstance(data, str):
            data = data.encode("utf-8")
        with self.lock:
            fid = self._open(path, OWRITE | OTRUNC)
            try:
                offset, chunk = 0, self.msize - IOHDR
                while offset < len(data) or offset == 0:
                    part = data[offset:offset + chunk]
                    _, body = self._call(Twrite, self._tag(), struct.pack("<IQI", fid, offset, len(part)) + part)
                    n = Reader(body).u32()
                    if n == 0 and part:
                        raise NinePError(f"{path}: short write")
                    offset += n
                    if not part:
                        break
            except NinePError:
                try:
                    self._clunk(fid)
                except NinePError:
                    pass
                raise
            self._clunk(fid)

    def ls(self, path: str = "/") -> list[dict]:
        with self.lock:
            fid = self._open(path, OREAD)
            try:
                data = self._read_all(fid)
            finally:
                self._clunk(fid)
        r, out = Reader(data), []
        while r.at < len(data):
            out.append(parse_stat(r))
        return out
