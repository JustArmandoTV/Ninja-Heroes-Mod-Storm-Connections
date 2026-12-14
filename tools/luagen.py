"""Lua-5.1-Bytecode (wie in sta_script.xfbin: little endian, int 4, size_t 8, Befehl 4, Zahl double) schreiben.

- write_function(f): Gegenstueck zu luadis.read_function (byte-genauer Roundtrip, siehe selftest())
- Script: einfache Stand-Demo-Skripte als Folge von Aufrufen globaler Funktionen mit konstanten Argumenten
  (Strings, Zahlen, Wahrheitswerte, globale Namen) plus Warten (ccScriptWaitStartFrame/ccScriptWait/ccSuspendScript),
  so wie die nativen Szenen-Skripte aufgebaut sind.
"""
import struct
import sys

sys.path.insert(0, r"C:\Users\DEIN_NAME\Desktop\Naruto Storm Impact\tools")
import luadis  # noqa: E402

HEADER = b"\x1bLuaQ\x00\x01\x04\x08\x04\x08\x00"
OP = {n: i for i, n in enumerate(luadis.OPS)}


def _int(v):
    return struct.pack("<i", v)


def _size(v):
    return struct.pack("<Q", v)


def _str(s):
    if s is None:
        return _size(0)
    b = s.encode("latin-1") + b"\0"
    return _size(len(b)) + b


def write_function(f):
    out = bytearray()
    out += _str(f["source"]) + _int(f["line"]) + _int(f["lastline"])
    out += bytes([f["nups"], f["nparams"], f["vararg"], f["maxstack"]])
    out += _int(len(f["code"])) + b"".join(struct.pack("<I", c) for c in f["code"])
    out += _int(len(f["consts"]))
    for c in f["consts"]:
        if c is None:
            out += b"\0"
        elif isinstance(c, bool):
            out += b"\x01" + bytes([1 if c else 0])
        elif isinstance(c, (int, float)):
            out += b"\x03" + struct.pack("<d", float(c))
        else:
            out += b"\x04" + _str(c)
    out += _int(len(f["protos"])) + b"".join(write_function(p) for p in f["protos"])
    out += _int(len(f["lineinfo"])) + b"".join(_int(v) for v in f["lineinfo"])
    out += _int(len(f["locals"]))
    for name, a, b in f["locals"]:
        out += _str(name) + _int(a) + _int(b)
    out += _int(len(f["upvals"])) + b"".join(_str(u) for u in f["upvals"])
    return bytes(out)


def dump_chunk(f):
    return HEADER + write_function(f)


def iABC(op, a, b, c):
    return OP[op] | (a << 6) | (c << 14) | (b << 23)


def iABx(op, a, bx):
    return OP[op] | (a << 6) | (bx << 14)


class Glob:
    """Argument: Wert einer globalen Variable (z. B. PL_ID_1SSK)."""
    def __init__(self, name):
        self.name = name


class Script:
    def __init__(self):
        self.code, self.consts, self.maxstack = [], [], 2

    def k(self, v):
        for i, c in enumerate(self.consts):
            if type(c) is type(v) and c == v:
                return i
        self.consts.append(v)
        return len(self.consts) - 1

    def call(self, fn, *args):
        """fn(args...) ohne Rueckgabewert: GETGLOBAL R0 fn; Argumente nach R1..Rn; CALL 0 n+1 1"""
        self.code.append(iABx("GETGLOBAL", 0, self.k(fn)))
        for i, a in enumerate(args, 1):
            if isinstance(a, bool):
                self.code.append(iABC("LOADBOOL", i, 1 if a else 0, 0))
            elif isinstance(a, Glob):
                self.code.append(iABx("GETGLOBAL", i, self.k(a.name)))
            elif isinstance(a, (int, float)):
                self.code.append(iABx("LOADK", i, self.k(float(a))))
            elif a is None:
                self.code.append(iABC("LOADNIL", i, i, 0))
            else:
                self.code.append(iABx("LOADK", i, self.k(str(a))))
        self.code.append(iABC("CALL", 0, len(args) + 1, 1))
        self.maxstack = max(self.maxstack, len(args) + 1)
        return self

    def wait(self, frames):
        """Wie native Skripte: ccScriptWaitStartFrame(0); ccScriptWait(n); ccSuspendScript()"""
        self.call("ccScriptWaitStartFrame", 0)
        self.call("ccScriptWait", frames)
        self.call("ccSuspendScript")
        return self

    def build(self):
        code = self.code + [iABC("RETURN", 0, 1, 0)]
        f = dict(source=None, line=0, lastline=0, nups=0, nparams=0, vararg=2, maxstack=self.maxstack,
                 code=code, consts=list(self.consts), protos=[], lineinfo=[], locals=[], upvals=[])
        return dump_chunk(f)


def selftest(paths):
    for p in paths:
        d = open(p, "rb").read()
        r = luadis.Reader(d)
        f = luadis.read_function(r)
        assert dump_chunk(f) == d[:r.p], p
    return True


if __name__ == "__main__":
    print("Roundtrip OK" if selftest(sys.argv[1:]) else "FEHLER")
