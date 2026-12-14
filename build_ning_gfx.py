"""Baut den Storm-4-Bildschirm "Ninja-Werkzeuge bearbeiten" (start_ning) fuer Connections (v52, Nutzerwunsch).

start_ning.gfx ist in Storm 4 und Connections identisch, wird von Connections aber nie geladen. Es importiert
  ..\\shop_cmn\\shop_cmn.swf   -> Connections hat shop_cmn umgebaut (eigene InputPad/KeyHelp/nut_help)
  ..\\duel_item\\duel_item.swf -> Connections hat duel_item umgebaut: nut_palet ohne all_duel_item_1..4 und ohne
                                 SetItemNum, nut_duel_item fehlt ganz (start_ning braucht beides).
Bibliotheksklassen gehen vor den eigenen Kopien (siehe v38, xcmn_list) -> beide auf die Storm-4-Fassung umlenken:
  OTHER/start_ning/start_nin4.gfx = start_ning.gfx, Importe shop_cmn.swf -> shop_cm4.swf, duel_item.swf -> duel_ite4.swf
  OTHER/duel_item/duel_ite4.gfx   = Storm-4-duel_item.gfx unveraendert (Importe xcmn_tex00/xcmn_font/xcmn_eff2/
                                    PLAT/item_plat gibt es in Connections)
  (shop_cm4.gfx baut build_shop_gfx.py.)
Nur Importpfade (gleiche Laenge), ABC und Grafik Byte fuer Byte gleich -> keine avm2-Stapelpruefung noetig
(DoABC wird hier gegengeprueft).
"""
import hashlib
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, r"C:\Users\DEIN_NAME\Desktop\NSUNS4 Engine\work")
from gfxinfo import header, tags  # noqa: E402

S4 = r"C:\Program Files (x86)\Steam\steamapps\common\NARUTO SHIPPUDEN Ultimate Ninja STORM 4\data\ui\flash\OTHER"
CONN = r"D:\SteamLibrary\steamapps\common\NARUTO X BORUTO Ultimate Ninja STORM CONNECTIONS\data\ui\flash\OTHER"
OUT = os.path.join(HERE, "build", "ui", "flash", "OTHER")
JOBS = [
    ("start_ning", "start_nin4", [(b"..\\shop_cmn\\shop_cmn.swf\x00", b"..\\shop_cmn\\shop_cm4.swf\x00"),
                                  (b"..\\duel_item\\duel_item.swf\x00", b"..\\duel_item\\duel_ite4.swf\x00")]),
    ("duel_item", "duel_ite4", []),
]
SAME_IN_CONN = {"start_ning"}  # Storm 4 == Connections (Gegenprobe)


sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "tools"))
from gfx_dim import add_dim  # noqa: E402  v73 Abdunkeln statt Unschaerfe

def abc_blobs(d):
    d, p = header(d)
    return [d[q:q + ln] for code, q, ln in tags(d, p, len(d)) if code == 82]


def imports(d):
    d, p = header(d)
    return [d[q:d.index(b"\x00", q)].decode() for code, q, ln in tags(d, p, len(d)) if code == 71]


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
        if src_dir in SAME_IN_CONN:
            c = open(os.path.join(CONN, src_dir, src_dir + ".gfx"), "rb").read()
            assert hashlib.md5(c).digest() == hashlib.md5(d).digest(), src_dir + " weicht ab"
        for imp in imports(out):  # jede importierte Datei muss es in Connections geben (oder wir bauen sie)
            rel = imp.replace("\\", "/")
            assert rel.startswith("../") and rel.endswith(".swf"), imp
            rel = rel[3:-4] + ".gfx"
            # PLAT: Connections' eigenes duel_item importiert ebenfalls ../duel_item/PLAT/item_plat.swf (liegt in WIN64)
            ok = any(os.path.exists(os.path.join(CONN, r)) for r in (rel, rel.replace("/PLAT/", "/WIN64/"))) or \
                os.path.exists(os.path.join(OUT, rel)) or rel in ("duel_item/duel_ite4.gfx",)
            assert ok, "Import fehlt: " + imp
        if src_dir == "start_ning":  # v73: Abdunkeln hinter den Ninja-Werkzeugen
            out, _ = add_dim(out)
        p = os.path.join(OUT, src_dir, new_name + ".gfx")
        os.makedirs(os.path.dirname(p), exist_ok=True)
        open(p, "wb").write(out)
        diff = sum(a != b for a, b in zip(out, d))
        print("ok %s.gfx <- Storm-4-%s.gfx (%d Bytes, %d Byte Importpfad geaendert, ABC gleich, md5 %s)" % (
            new_name, src_dir, len(out), diff, hashlib.md5(out).hexdigest()[:8]))
        print("   Importe:", ", ".join(imports(out)))


if __name__ == "__main__":
    main()
