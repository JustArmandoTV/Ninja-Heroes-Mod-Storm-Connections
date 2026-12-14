"""Baut die Item-Liste (start_item.gfx) fuer den Ninja-Heroes-Hub.

Problem (Test v37): start_item.gfx ist in Storm 4 und Connections identisch, importiert aber die Bibliothek
..\\xcmn_list\\xcmn_list.swf. Deren nut_list ist in Connections umgebaut: mc_list_00..10, keine Cursor mc_cursol_t/b,
Leisten mit mc_txt_list statt txt_list. Initialize (getChildByName("mc_cursol_t").visible) bricht dort ab -> Platzhalter.

Loesung (nativ): Storm 4s xcmn_list.gfx unveraendert als xcmn_list/xcmn_lis4.gfx mitliefern und in start_item.gfx nur
den Importpfad darauf umbiegen (gleiche Laenge, ABC/Grafik bleiben Byte fuer Byte gleich). Das Startmenue (start_top)
benutzt weiter die Connections-Bibliothek.
"""
import hashlib
import os
import shutil
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.join(HERE, "tools"), r"C:\Users\DEIN_NAME\Desktop\NSUNS4 Engine\work"]
S4 = r"C:\Program Files (x86)\Steam\steamapps\common\NARUTO SHIPPUDEN Ultimate Ninja STORM 4\data\ui\flash\OTHER"
CONN = r"D:\SteamLibrary\steamapps\common\NARUTO X BORUTO Ultimate Ninja STORM CONNECTIONS\data\ui\flash\OTHER"
ORIG = os.path.join(HERE, "original", "start_item.gfx")
OUT_ITEM = os.path.join(HERE, "build", "ui", "flash", "OTHER", "start_item", "start_item.gfx")
OUT_LIB = os.path.join(HERE, "build", "ui", "flash", "OTHER", "xcmn_list", "xcmn_lis4.gfx")
OLD = b"..\\xcmn_list\\xcmn_list.swf\0"
NEW = b"..\\xcmn_list\\xcmn_lis4.swf\0"

# v71 Nutzer (Bild Menue "Ninjas"): "etwas wie eine box schaut nach links raus" - der Auswahlbalken (anm_bar, Sprite 5,
# mc_bar_base1 = xcmn_menu.nut_frame_bg, Breite 11.91) ragt links ~300 px ueber die Liste hinaus (auch Storm 4 so).
SPRITE_BAR = 5
# nut_frame_bg ist nicht mittig: je Einheit links -58.0, rechts +41.9 (Bild: Balken 655..1845 px, Ursprung 1346 px,
# Massstab 1:1 - Zeilenabstand 77 = 77 px). Neue linke Kante BAR_LEFT, rechte Kante bleibt bei +499.
BAR_SX0, BAR_L0, BAR_R0 = 11.91, -58.02, 41.9
BAR_LEFT = -450.0


class _Bits:
    def __init__(s, d, p): s.d, s.p, s.b = d, p, 0
    def u(s, n):
        v = 0
        for _ in range(n):
            v = (v << 1) | ((s.d[s.p] >> (7 - s.b)) & 1)
            s.b += 1
            if s.b == 8: s.b = 0; s.p += 1
        return v
    def s_(s, n):
        v = s.u(n)
        return v - (1 << n) if n and v >> (n - 1) else v
    def end(s): return s.p + (1 if s.b else 0)


sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "tools"))
from gfx_dim import add_dim  # noqa: E402  v73 Abdunkeln statt Unschaerfe

def _read_matrix(d, p):
    b = _Bits(d, p)
    sx = sy = 1.0
    if b.u(1):
        n = b.u(5); sx = b.s_(n) / 65536.0; sy = b.s_(n) / 65536.0
    if b.u(1):
        n = b.u(5); r0 = b.s_(n); r1 = b.s_(n)
        assert r0 == 0 and r1 == 0, "Balken gedreht?"
    n = b.u(5)
    tx = b.s_(n); ty = b.s_(n)
    return sx, sy, tx, ty, b.end()


def patch_bar(d):
    from gfxinfo import header
    from build_namepl_gfx import tag, matrix
    from build_duel_terms_gfx import rawtags
    d, p = header(d)
    out, n = bytearray(d[:p]), 0
    for code, raw, q, ln in rawtags(d, p, len(d)):
        body = d[q:q + ln]
        if code != 39 or struct.unpack_from("<H", body, 0)[0] != SPRITE_BAR:
            out += d[raw:q + ln]
            continue
        inner = bytearray(body[:4])
        for c2, r2, q2, l2 in rawtags(d, q + 4, q + ln):
            b2 = d[q2:q2 + l2]
            if c2 == 70 and b"nut_frame_bg\0" in b2 and b2.endswith(b"mc_bar_base1\0"):
                f1, f2 = b2[0], b2[1]
                assert f1 & 0x04 and f2 & 0x08 and not f1 & 0x02, (f1, f2)  # Matrix, Klassenname, keine Figur-ID
                e = b2.index(b"\0", 4) + 1
                sx, sy, tx, ty, me = _read_matrix(b2, e)
                assert abs(sx - BAR_SX0) < 0.01 and tx == 0, (sx, tx)
                right = BAR_R0 * BAR_SX0
                nsx = (right - BAR_LEFT) / (BAR_R0 - BAR_L0)
                cx = right - BAR_R0 * nsx
                b2 = b2[:e] + matrix(nsx, sy, int(round(cx * 20)), ty) + b2[me:]
                inner += tag(70, b2)
                n += 1
                continue
            inner += d[r2:q2 + l2]
        out += tag(39, bytes(inner))
    assert n == 3, n  # Bild "on" (2 Ebenen) + "enter"
    struct.pack_into("<I", out, 4, len(out))
    return bytes(out)


def main():
    os.makedirs(os.path.dirname(ORIG), exist_ok=True)
    if not os.path.exists(ORIG):
        shutil.copy2(os.path.join(CONN, "start_item", "start_item.gfx"), ORIG)
    d = open(ORIG, "rb").read()
    s4 = open(os.path.join(S4, "start_item", "start_item.gfx"), "rb").read()
    assert hashlib.md5(d).digest() == hashlib.md5(s4).digest(), "start_item.gfx weicht von Storm 4 ab"
    assert d[:3] == b"GFX" and d.count(OLD) == 1, d.count(OLD)
    out = d.replace(OLD, NEW)
    assert len(out) == len(d) and sum(a != b for a, b in zip(out, d)) == 1
    out = patch_bar(out)
    out, dim_id = add_dim(out)  # v73: Abdunkeln hinter Item-/Ninjas-Liste
    lib = open(os.path.join(S4, "xcmn_list", "xcmn_list.gfx"), "rb").read()
    assert b"mc_cursol_t" in lib and b"mc_cursol_b" in lib
    for p, data in ((OUT_ITEM, out), (OUT_LIB, lib)):
        os.makedirs(os.path.dirname(p), exist_ok=True)
        open(p, "wb").write(data)
    print("ok start_item.gfx (Import -> xcmn_lis4.swf), xcmn_lis4.gfx = Storm-4-xcmn_list (%d Bytes)" % len(lib))


if __name__ == "__main__":
    main()
