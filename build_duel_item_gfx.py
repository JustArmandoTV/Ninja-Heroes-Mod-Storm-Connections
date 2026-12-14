"""v69: Werkzeug-Anzahl im Kampf wie Storm 4 (Nutzer nach Test v68: "Ninjawerkzeuge brauchen eine Zahl fuer jedes item
das sagt wie viele du dabei hast und noch hast wie bei storm 4"; Platz: "Anzahl oben rechts" - unten rechts steht in
Connections die Tasten-Zahl 1-4; beide Seiten).

Storm 4 (duel_item.gfx, all_duel_item_N = Sprite 3): smb_font "txt_stock" (Klasse script.xcmn_font.smb_font) bei
(26, 21) unten rechts am Kreis, gesetzt von nut_palet.SetItemNum. Connections' Kreis mc_item_gauge (Sprite 10, gleiche
Lage/Groesse, dmy_item bei 0/0, Tasten-Zahl nut_btn bei (29, 26)) hat kein Zahlfeld und nut_palet kein SetItemNum.

  OTHER/duel_item/duel_item.gfx = Connections-duel_item.gfx mit
   - neuem ImportAssets2 "../xcmn/xcmn_font.swf" (Klasse ueber die Anwendungsdomaene, wie Storm 4)
   - in mc_item_gauge (Sprite 10, Bild 1) einer PlaceObject3-Platzierung script.xcmn_font.smb_font "txt_stock",
     Tiefe STOCK_DEPTH, oben rechts (STOCK_X, STOCK_Y)
  ABC und alles Uebrige bleiben Byte fuer Byte. Text setzt die DLL (SetText): im Ninja Battle die Anzahl, sonst leer.
"""
import hashlib
import os
import shutil
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.join(HERE, "tools"), r"C:\Users\DEIN_NAME\Desktop\NSUNS4 Engine\work"]
from gfxinfo import header, tags  # noqa: E402
from build_namepl_gfx import tag, matrix  # noqa: E402
from build_duel_terms_gfx import rawtags, place3_class  # noqa: E402

CONN = r"D:\SteamLibrary\steamapps\common\NARUTO X BORUTO Ultimate Ninja STORM CONNECTIONS\data\ui\flash\OTHER"
GAME_FILE = os.path.join(CONN, "duel_item", "duel_item.gfx")
ORIG = os.path.join(HERE, "original", "duel_item.gfx")
ORIG_MD5 = "f0946cf57cd92ea1159a315841cf9ef7"
OUT = os.path.join(HERE, "build", "ui", "flash", "OTHER", "duel_item", "duel_item.gfx")

IMPORT_URL = b"../xcmn/xcmn_font.swf"
STOCK_CLASS = b"script.xcmn_font.smb_font"
STOCK_NAME = b"txt_stock"
SPRITE_GAUGE = 10
STOCK_DEPTH = 40
# Storm 4 unten rechts (26, 21); Textfeld (smb_font) ~ 0..40 hoch, Ziffermitte ~ +20 -> gespiegelt nach oben rechts
STOCK_X, STOCK_Y = 26.0, -58.0
# v70 Test v69 (Bild): Ziffer bei Kreismitte +(40, -50), "etwas zu gross und hinter dem HUD" (vom Nachbarkreis verdeckt)
# -> Groesse 0.7, Ziffermitte gespiegelt zur Tasten-Zahl (29, 26) bei (30, -26): Ursprung = Mitte - (14, 8) * 0.7
STOCK_SCALE = 0.7
STOCK_X, STOCK_Y = 20.0, -32.0


def build():
    if not os.path.exists(ORIG):
        os.makedirs(os.path.dirname(ORIG), exist_ok=True)
        shutil.copy2(GAME_FILE, ORIG)
        print("Original gesichert:", ORIG)
    orig = open(ORIG, "rb").read()
    assert orig[:3] == b"GFX", orig[:3]
    assert hashlib.md5(orig).hexdigest() == ORIG_MD5, "original/duel_item.gfx ist nicht das Connections-Original"
    d, p = header(orig)
    out = bytearray(d[:p])
    last_import, parts, done = None, [], 0
    for code, raw_start, q, ln in rawtags(d, p, len(d)):
        body = d[q:q + ln]
        if code == 71:
            assert IMPORT_URL not in body
            last_import = len(parts)
        if code == 39 and struct.unpack_from("<H", body, 0)[0] == SPRITE_GAUGE:
            inner, placed = bytearray(body[:4]), False
            for c2, r2, q2, l2 in rawtags(d, q + 4, q + ln):
                if c2 in (26, 70, 5, 28):
                    b2 = d[q2:q2 + l2]
                    dep = struct.unpack_from("<H", b2, {26: 1, 70: 2, 5: 2, 28: 0}[c2])[0]
                    assert dep != STOCK_DEPTH, "Tiefe belegt"
                if c2 == 1 and not placed:
                    inner += place3_class(STOCK_DEPTH, STOCK_CLASS, STOCK_NAME,
                                          matrix(STOCK_SCALE, STOCK_SCALE, int(round(STOCK_X * 20)), int(round(STOCK_Y * 20))))
                    placed = True
                inner += d[r2:q2 + l2]
            assert placed
            parts.append(tag(39, bytes(inner)))
            done += 1
            continue
        parts.append(d[raw_start:q + ln])
    assert last_import is not None and done == 1
    parts.insert(last_import + 1, tag(71, IMPORT_URL + b"\0" + b"\x01\x00\x00\x00"))
    for x in parts:
        out += x
    struct.pack_into("<I", out, 4, len(out))
    os.makedirs(os.path.dirname(OUT), exist_ok=True)
    open(OUT, "wb").write(out)

    # Gegenprobe
    d2, p2 = header(bytes(out))
    codes1 = [c for c, _, _ in tags(d, p, len(d))]
    codes2 = [c for c, _, _ in tags(d2, p2, len(d2))]
    assert codes2.count(71) == codes1.count(71) + 1 and len(codes2) == len(codes1) + 1, (len(codes1), len(codes2))
    abc1 = [d[q:q + ln] for c, q, ln in tags(d, p, len(d)) if c == 82]
    abc2 = [d2[q:q + ln] for c, q, ln in tags(d2, p2, len(d2)) if c == 82]
    assert abc1 == abc2, "ABC veraendert"
    found = 0
    for c, q, ln in tags(d2, p2, len(d2)):
        if c == 39 and struct.unpack_from("<H", d2, q)[0] == SPRITE_GAUGE:
            for c2, q2, l2 in tags(d2, q + 4, q + ln):
                found += c2 == 70 and STOCK_CLASS in d2[q2:q2 + l2] and STOCK_NAME in d2[q2:q2 + l2]
    assert found == 1, found
    print("ok", OUT, len(orig), "->", len(out), "md5", hashlib.md5(out).hexdigest())


if __name__ == "__main__":
    build()
