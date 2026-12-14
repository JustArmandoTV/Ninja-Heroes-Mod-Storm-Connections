"""Baut die Storm-4-Ladenoberflaeche fuer das Bandai-Warenhaus (Nutzerwunsch: Storm-4-Ladenmenue, nur Kaufen).

Connections hat ein umgebautes shop_cmn (Kopfleiste mit 14 Leisten, Sammelrate, xcmn_header) und benutzt es selbst
im Online-Laden -> nicht ersetzen. Stattdessen zwei NEUE lose Dateien (wie xcmn_lis4.gfx bei der Item-Liste):
  OTHER/shop_cmn/shop_cm4.gfx  = Storm-4-shop_cmn.gfx, Import xcmn_list.swf -> xcmn_lis4.swf (Storm-4-Bibliothek)
  OTHER/shop_list/shop_lis4.gfx = Storm-4-shop_list.gfx (= Connections), Import shop_cmn.swf -> shop_cm4.swf
Nur Importpfade (gleiche Laenge), ABC und Grafik bleiben Byte fuer Byte gleich -> keine avm2-Stapelpruefung noetig
(wird hier trotzdem gegengeprueft: DoABC unveraendert).
"""
import hashlib
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, r"C:\Users\DEIN_NAME\Desktop\NSUNS4 Engine\work")
from gfxinfo import header, tags  # noqa: E402

S4 = r"C:\Program Files (x86)\Steam\steamapps\common\NARUTO SHIPPUDEN Ultimate Ninja STORM 4\data\ui\flash\OTHER"
CONN = r"D:\SteamLibrary\steamapps\common\NARUTO X BORUTO Ultimate Ninja STORM CONNECTIONS\data\ui\flash\OTHER"
OUT = os.path.join(HERE, "build", "ui", "flash", "OTHER")
JOBS = [
    ("shop_cmn", "shop_cm4", [(b"../xcmn_list/xcmn_list.swf\0", b"../xcmn_list/xcmn_lis4.swf\0")]),
    ("shop_list", "shop_lis4", [(b"..\\shop_cmn\\shop_cmn.swf\0", b"..\\shop_cmn\\shop_cm4.swf\0"),
                                (b"../shop_cmn/shop_cmn.swf\0", b"../shop_cmn/shop_cm4.swf\0")]),
]


def abc_blobs(d):
    d, p = header(d)
    return [d[q:q + ln] for code, q, ln in tags(d, p, len(d)) if code == 82]


def main():
    for src_dir, new_name, repl in JOBS:
        d = open(os.path.join(S4, src_dir, src_dir + ".gfx"), "rb").read()
        assert d[:3] == b"GFX", src_dir
        out = d
        for old, new in repl:
            assert len(old) == len(new) and out.count(old) == 1, (src_dir, old, out.count(old))
            out = out.replace(old, new)
        assert len(out) == len(d)
        assert abc_blobs(out) == abc_blobs(d), "ABC veraendert"
        if src_dir == "shop_list":  # Storm 4 und Connections identisch (Connections' eigener Laden nutzt dieselbe Datei)
            c = open(os.path.join(CONN, src_dir, src_dir + ".gfx"), "rb").read()
            assert hashlib.md5(c).digest() == hashlib.md5(d).digest(), "shop_list weicht ab"
        p = os.path.join(OUT, src_dir, new_name + ".gfx")
        os.makedirs(os.path.dirname(p), exist_ok=True)
        open(p, "wb").write(out)
        diff = sum(a != b for a, b in zip(out, d))
        print("ok %s.gfx <- Storm-4-%s.gfx (%d Bytes, %d Byte Importpfad geaendert, ABC gleich, md5 %s)" % (
            new_name, src_dir, len(out), diff, hashlib.md5(out).hexdigest()[:8]))
    _ = struct


if __name__ == "__main__":
    main()
