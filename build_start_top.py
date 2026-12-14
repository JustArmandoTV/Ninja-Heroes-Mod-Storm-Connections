"""Baut start_top.gfx (Storm-4-Abenteuer-Startmenue) fuer den Ninja-Heroes-Hub.

Einzige Aenderung: Der Menuetext "txt_menu" (script.xcmn_font.smb_font, PlaceObject3 im Sprite start_top_fla.smb_menu_5)
wird um DY_PX Bildpunkte nach unten geschoben. Mit der Connections-Schrift sass er im oberen Teil der Leisten
(Test v32, Wunsch: Text in den Leisten zentrieren). Grafik und Ablauf bleiben nativ.

Nutzung: python build_start_top.py [--noop]
"""
import os
import shutil
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, r"C:\Users\DEIN_NAME\Desktop\NSUNS4 Engine\work")
from gfxinfo import header, tags  # noqa: E402
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "tools"))
from gfx_dim import add_dim  # noqa: E402  v73 Abdunkeln statt Unschaerfe

GAME_GFX = r"D:\SteamLibrary\steamapps\common\NARUTO X BORUTO Ultimate Ninja STORM CONNECTIONS\data\ui\flash\OTHER\start_top\start_top.gfx"
ORIG = os.path.join(HERE, "original", "start_top.gfx")
OUT = os.path.join(HERE, "build", "ui", "flash", "OTHER", "start_top", "start_top.gfx")
SPRITE_NAME = "start_top_fla.smb_menu_5"
TEXT_NAME = b"txt_menu"
DY_PX = 9  # Buehnen-Bildpunkte (Buehne 1920x1080 = Bildschirm; Text sass ca. 9 px zu hoch, Screenshot v32)


class Bits:
    def __init__(self, d, p):
        self.d, self.bit = d, p * 8

    def u(self, n):
        v = 0
        for _ in range(n):
            v = (v << 1) | ((self.d[self.bit >> 3] >> (7 - (self.bit & 7))) & 1)
            self.bit += 1
        return v

    def s(self, n):
        v = self.u(n)
        return v - (1 << n) if n and v >> (n - 1) else v


def read_matrix(d, p):
    b = Bits(d, p)
    m = {"scale": None, "rotate": None}
    if b.u(1):
        n = b.u(5); m["scale"] = (b.s(n), b.s(n))
    if b.u(1):
        n = b.u(5); m["rotate"] = (b.s(n), b.s(n))
    n = b.u(5); m["tx"], m["ty"] = b.s(n), b.s(n)
    return m, (b.bit + 7) // 8 - p  # Laenge in Bytes


def nbits(*vals):
    n = 1
    for v in vals:
        while not (-(1 << (n - 1)) <= v < (1 << (n - 1))):
            n += 1
    return n


def write_matrix(m):
    bits = []

    def put(v, n):
        bits.extend((v >> (n - 1 - i)) & 1 for i in range(n))
    for key in ("scale", "rotate"):
        if m[key] is None:
            put(0, 1)
        else:
            n = nbits(*m[key]); put(1, 1); put(n, 5); put(m[key][0] & ((1 << n) - 1), n); put(m[key][1] & ((1 << n) - 1), n)
    if m["tx"] == 0 and m["ty"] == 0:
        put(0, 5)
    else:
        n = nbits(m["tx"], m["ty"]); put(n, 5); put(m["tx"] & ((1 << n) - 1), n); put(m["ty"] & ((1 << n) - 1), n)
    bits.extend([0] * (-len(bits) % 8))
    return bytes(int("".join(map(str, bits[i:i + 8])), 2) for i in range(0, len(bits), 8))


def tag(code, payload, long_hdr=False):
    if len(payload) < 0x3f and not long_hdr:
        return struct.pack("<H", (code << 6) | len(payload)) + payload
    return struct.pack("<HI", (code << 6) | 0x3f, len(payload)) + payload


def patch_place3(pl, dy):
    """PlaceObject3 mit Klassenname, Matrix, Name -> Matrix ty += dy. Liefert neue Nutzdaten oder None."""
    f1, f2 = pl[0], pl[1]
    if not (f1 & 0x04) or not (f1 & 0x20) or not (f2 & 0x08) or (f1 & 0x02) or (f2 & 0x10):
        return None  # nur: Matrix + Name + Klassenname, ohne Zeichen-ID/Bild
    o = 4  # Flags (2) + Tiefe (2)
    e = pl.index(b"\0", o) + 1  # Klassenname
    m, mlen = read_matrix(pl, e)
    rest = pl[e + mlen:]
    if f1 & 0x08:  # ColorTransform vor dem Namen -> nicht unterstuetzt
        return None
    if not rest.startswith(TEXT_NAME + b"\0"):
        return None
    old = (m["tx"], m["ty"])
    m["ty"] += dy
    new = pl[:e] + write_matrix(m) + rest
    assert read_matrix(new, e)[0]["ty"] == old[1] + dy
    print("txt_menu: Matrix %s -> (%d, %d) Twips" % (old, m["tx"], m["ty"]))
    return new


def main():
    os.makedirs(os.path.dirname(ORIG), exist_ok=True)
    if not os.path.exists(ORIG):
        shutil.copy2(GAME_GFX, ORIG)
    d = open(ORIG, "rb").read()
    assert d[:3] == b"GFX"
    _, p = header(d)
    names = {}
    for code, q, ln in tags(d, p, len(d)):
        if code == 76:
            n, o = struct.unpack_from("<H", d, q)[0], q + 2
            for _ in range(n):
                cid = struct.unpack_from("<H", d, o)[0]
                e = d.index(b"\0", o + 2)
                names[d[o + 2:e].decode()] = cid
                o = e + 1
    sid = names[SPRITE_NAME]
    dy = 0 if "--noop" in sys.argv else DY_PX * 20
    out = bytearray(d[:p])
    pos = p
    hits = 0
    for code, q, ln in tags(d, p, len(d)):
        if code == 39 and struct.unpack_from("<H", d, q)[0] == sid:
            body = bytearray(d[q:q + 4])
            prev = q + 4  # Beginn des naechsten Untertags (Kopf)
            for c2, q2, l2 in tags(d, q + 4, q + ln):
                new = patch_place3(d[q2:q2 + l2], dy) if c2 == 70 and dy else None
                if new is not None:
                    hits += 1
                    body += tag(c2, new)
                else:
                    if c2 == 70 and patch_place3(d[q2:q2 + l2], 0) is not None:
                        hits += 1
                    body += d[prev:q2 + l2]  # Original samt Kopf
                prev = q2 + l2
            out += tag(39, bytes(body), long_hdr=(q - pos) == 6)
        else:
            out += d[pos:q + ln]
        pos = q + ln
    out += d[pos:]
    struct.pack_into("<I", out, 4, len(out))
    assert hits == 1, hits
    if "--noop" in sys.argv:
        assert bytes(out) == d, "Noop-Build nicht identisch"
        print("noop identisch")
        return
    out, dim_id = add_dim(bytes(out))  # v73: Abdunkeln hinter dem Menue
    print("Abdunkel-Flaeche", dim_id)
    os.makedirs(os.path.dirname(OUT), exist_ok=True)
    open(OUT, "wb").write(out)
    print("ok", len(d), "->", len(out))


if __name__ == "__main__":
    main()
