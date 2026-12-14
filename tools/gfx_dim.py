"""v73: Abdunkeln hinter Hub-Menues (Nutzer: statt Unschaerfe, die die Eingabe stoerte).

add_dim(gfx) legt in den Haupt-Zeitstrahl eines Menue-Films eine bildschirmfuellende schwarze Flaeche (DefineShape3,
Deckkraft DIM_ALPHA) UNTER den Film-Inhalt: das bisherige Wurzel-Objekt all_nut (Tiefe 1) wandert auf Tiefe 2, die
Flaeche liegt auf Tiefe 1. ActionScript spricht all_nut nur ueber den Namen an; ABC bleibt unveraendert.
"""
import os
import struct
import sys

sys.path.insert(0, r"C:\Users\DEIN_NAME\Desktop\NSUNS4 Engine\work")
from gfxinfo import header, tags  # noqa: E402

DIM_ALPHA = 0x8C  # ca. 55 %
# Buehne 1920x1080 (Twips x20), grosszuegig ueber den Rand
X0, Y0, X1, Y1 = -200 * 20, -200 * 20, 2120 * 20, 1280 * 20


class BitW:
    def __init__(self):
        self.b, self.n = bytearray(), 0

    def u(self, v, n):
        for i in range(n - 1, -1, -1):
            if self.n % 8 == 0:
                self.b.append(0)
            self.b[-1] |= ((v >> i) & 1) << (7 - self.n % 8)
            self.n += 1

    def s(self, v, n):
        self.u(v & ((1 << n) - 1), n)


def sbits(*vals):
    n = 1
    for v in vals:
        while not (-(1 << (n - 1)) <= v < (1 << (n - 1))):
            n += 1
    return n


def rect(x0, x1, y0, y1):
    w = BitW()
    n = sbits(x0, x1, y0, y1)
    w.u(n, 5)
    for v in (x0, x1, y0, y1):
        w.s(v, n)
    return bytes(w.b)


def tag(code, payload):
    if len(payload) < 0x3f:
        return struct.pack("<H", (code << 6) | len(payload)) + payload
    return struct.pack("<HI", (code << 6) | 0x3f, len(payload)) + payload


def shape3(cid):
    body = struct.pack("<H", cid) + rect(X0, X1, Y0, Y1)
    body += bytes([1, 0x00, 0, 0, 0, DIM_ALPHA])  # 1 Fuellstil: einfarbig RGBA
    body += bytes([0])  # 0 Linienstile
    body += bytes([0x10])  # NumFillBits 1, NumLineBits 0
    w = BitW()
    # StyleChange: Type 0, NewStyles 0, LineStyle 0, FillStyle1 1, FillStyle0 0, MoveTo 1
    w.u(0b000101, 6)
    n = sbits(X0, Y0)
    w.u(n, 5); w.s(X0, n); w.s(Y0, n)
    w.u(1, 1)  # FillStyle1 = 1
    for dx, dy in ((X1 - X0, 0), (0, Y1 - Y0), (X0 - X1, 0), (0, Y0 - Y1)):
        nb = sbits(dx, dy)
        w.u(1, 1); w.u(1, 1); w.u(nb - 2, 4)
        if dx and dy:
            w.u(1, 1); w.s(dx, nb); w.s(dy, nb)
        else:
            w.u(0, 1); w.u(1 if dy else 0, 1); w.s(dy if dy else dx, nb)
    w.u(0, 6)  # EndShape
    return tag(32, body + bytes(w.b))


def add_dim(d):
    assert d[:3] == b"GFX"
    _, p = header(d)
    root, prev = [], p
    for code, q, ln in tags(d, p, len(d)):
        root.append((code, q, ln, prev))
        prev = q + ln
    max_id, place = 0, None
    for code, q, ln, st in root:
        if code in (2, 22, 32, 83, 39, 37, 11, 33, 48, 75, 36, 20, 1001, 1009, 1008, 1003):
            max_id = max(max_id, struct.unpack_from("<H", d, q)[0])
        if code in (57, 71):  # Importe vergeben auch IDs
            o = d.index(b"\0", q) + 1
            if code == 71:
                o += 2
            n = struct.unpack_from("<H", d, o)[0]; o += 2
            for _ in range(n):
                max_id = max(max_id, struct.unpack_from("<H", d, o)[0])
                o = d.index(b"\0", o + 2) + 1
        if code in (26, 70) or code == 28:
            depth = struct.unpack_from("<H", d, q + (2 if code == 70 else 1 if code == 26 else 0))[0]
            assert depth != 2, "Tiefe 2 schon belegt"
            if code in (26, 70) and depth == 1:
                assert place is None, "mehrere Wurzel-Objekte auf Tiefe 1"
                place = (code, q, ln, st)
            if code == 28:
                assert depth != 1, "RemoveObject2 Tiefe 1"
    assert place, "kein Wurzel-Objekt auf Tiefe 1"
    code, q, ln, start = place
    off = q + (2 if code == 70 else 1)
    cid = max_id + 1
    # Ersatz-Tag fuer das Wurzel-Objekt mit Tiefe 2
    body = bytearray(d[q:q + ln])
    struct.pack_into("<H", body, off - q, 2)
    dim = shape3(cid) + tag(26, bytes([0x06]) + struct.pack("<HH", 1, cid) + bytes([0x00]))
    new_place = d[start:q] + bytes(body)
    out = bytearray(d[:start]) + dim + new_place + d[q + ln:]
    struct.pack_into("<I", out, 4, len(out))
    return bytes(out), cid


if __name__ == "__main__":
    src = sys.argv[1]
    out, cid = add_dim(open(src, "rb").read())
    print("ok", src, "Flaeche", cid, len(out))
