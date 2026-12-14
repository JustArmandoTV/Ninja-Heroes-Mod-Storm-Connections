"""v60: Kampfvorgaben-Bildschirm (duel_terms) mit Online-Rang (Nutzerwunsch nach Test v58: "Da wo der Rang steht soll
eins der Online Raenge stehen", Auswahl: die 10 Connections-Raenge).

  OTHER/duel_terms/duel_terms.gfx = Connections-duel_terms.gfx mit
   - neuem ImportAssets2 "../icon_rank_bp/icon_rank_bp.swf" (ohne Namen, wie net_match_rank: die Klasse wird ueber die
     Anwendungsdomaene gefunden)
   - im Fenster mc_win (Sprite 30, Bild 1) einer neuen PlaceObject3-Platzierung per Klassenname
     script.icon_rank_bp.nut_rank_icon, Name nh_rank, an der Stelle des Buchstaben-Rangs mc_rate (568.05, -212.45),
     Tiefe 70 (ueber allem), Groesse NH_RANK_SCALE
  ABC und alles Uebrige bleiben Byte fuer Byte. Die DLL (nh_ui_invoke) blendet nh_rank ausserhalb Ninja Battles aus
  und setzt im Ninja Battle mc_rate aus, nh_rank sichtbar + setRank(1..40).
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

CONN = r"D:\SteamLibrary\steamapps\common\NARUTO X BORUTO Ultimate Ninja STORM CONNECTIONS\data\ui\flash\OTHER"
GAME_FILE = os.path.join(CONN, "duel_terms", "duel_terms.gfx")
ORIG = os.path.join(HERE, "original", "duel_terms.gfx")
OUT = os.path.join(HERE, "build", "ui", "flash", "OTHER", "duel_terms", "duel_terms.gfx")

IMPORT_URL = b"../icon_rank_bp/icon_rank_bp.swf"
RANK_CLASS = b"script.icon_rank_bp.nut_rank_icon"
RANK_NAME = b"nh_rank"
SPRITE_WIN = 30           # mc_win
RANK_DEPTH = 70           # frei (Sprite 30 nutzt bis 62)
RANK_X, RANK_Y = 568.05, -212.45   # mc_rate (Bild 1)
NH_RANK_SCALE = 0.45      # Rang-Symbol ~ 200..270 px hoch -> ~ 90..120 px (Buchstabe 0.194 * 582 = 113 px)


def rawtags(d, p, end):
    while p < end:
        start = p
        cl = struct.unpack_from("<H", d, p)[0]; p += 2
        code, ln = cl >> 6, cl & 0x3f
        if ln == 0x3f:
            ln = struct.unpack_from("<I", d, p)[0]; p += 4
        yield code, start, p, ln
        p += ln
        if code == 0:
            break


def place3_class(depth, cls, name, mtx):
    return tag(70, bytes([0x24, 0x08]) + struct.pack("<H", depth) + cls + b"\0" + mtx + name + b"\0")


def build():
    if not os.path.exists(ORIG):
        os.makedirs(os.path.dirname(ORIG), exist_ok=True)
        shutil.copy2(GAME_FILE, ORIG)
        print("Original gesichert:", ORIG)
    orig = open(ORIG, "rb").read()
    assert orig[:3] == b"GFX", orig[:3]
    print("Original md5", hashlib.md5(orig).hexdigest(), len(orig))
    d, p = header(orig)
    out = bytearray(d[:p])
    last_import = None
    parts = []
    for code, raw_start, q, ln in rawtags(d, p, len(d)):
        body = d[q:q + ln]
        if code == 71:
            assert IMPORT_URL not in body
            last_import = len(parts)
        if code == 39 and struct.unpack_from("<H", body, 0)[0] == SPRITE_WIN:
            sid, fc = struct.unpack_from("<HH", body, 0)
            inner = bytearray(body[:4])
            placed = False
            names = []
            for c2, r2, q2, l2 in rawtags(d, q + 4, q + ln):
                if c2 in (26, 70):
                    b2 = d[q2:q2 + l2]
                    depth = struct.unpack_from("<H", b2, 2)[0]
                    assert depth != RANK_DEPTH, "Tiefe belegt"
                if c2 == 1 and not placed:
                    inner += place3_class(RANK_DEPTH, RANK_CLASS, RANK_NAME,
                                          matrix(NH_RANK_SCALE, NH_RANK_SCALE, int(round(RANK_X * 20)),
                                                 int(round(RANK_Y * 20))))
                    placed = True
                inner += d[r2:q2 + l2]
            assert placed
            parts.append(tag(39, bytes(inner)))
            continue
        parts.append(d[raw_start:q + ln])
    assert last_import is not None
    imp = tag(71, IMPORT_URL + b"\0" + b"\x01\x00\x00\x00")
    parts.insert(last_import + 1, imp)
    for x in parts:
        out += x
    struct.pack_into("<I", out, 4, len(out))
    os.makedirs(os.path.dirname(OUT), exist_ok=True)
    open(OUT, "wb").write(out)

    # Gegenprobe: neu einlesen, Platzierung + Import vorhanden, sonst gleiche Tag-Folge
    d2, p2 = header(bytes(out))
    codes1 = [c for c, _, _ in tags(d, p, len(d))]
    codes2 = [c for c, _, _ in tags(d2, p2, len(d2))]
    assert codes2.count(71) == codes1.count(71) + 1 and len(codes2) == len(codes1) + 1, (len(codes1), len(codes2))
    found = 0
    for c, q, ln in tags(d2, p2, len(d2)):
        if c == 39 and struct.unpack_from("<H", d2, q)[0] == SPRITE_WIN:
            for c2, q2, l2 in tags(d2, q + 4, q + ln):
                found += c2 == 70 and RANK_CLASS in d2[q2:q2 + l2] and RANK_NAME in d2[q2:q2 + l2]
    assert found == 1, found
    print("ok", OUT, len(orig), "->", len(out), "md5", hashlib.md5(out).hexdigest())


if __name__ == "__main__":
    build()
