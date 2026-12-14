"""v64: Online-Namensanzeige im Ninja Battle (Nutzerwunsch nach Test v62/v63: "der erfundene Spielername wie bei Online
anstatt des Charakternamens, mein Name von Steam, Rang am Ende des Namens sowie die KP").

Connections zeigt Spielernamen im Online-Kampf mit gauge_net.gfx (Klasse networkHud 0x7d5b90, nur mit Online-
Verwalter [0x21c29c0]): _root.all_nut.all_net1p / all_net2p (nut_net1p/nut_net2p), Initialize(Name, Wellen-Stufe)
schreibt txt_id (smb_font, 1P links bei x 41, 2P rechtsbuendig bei x -41) und blendet mc_wav ein/aus.

  OTHER/gauge_net/nh_gaugenet.gfx (neue lose Datei; das Original bleibt fuer Online unberuehrt) =
  Connections-gauge_net.gfx mit
   - ImportAssets2 "../icon_rank_bp/icon_rank_bp.swf" (wie duel_terms v60)
   - in nut_net1p und nut_net2p (Sprite 1/2, Bild 1) je einer Platzierung script.icon_rank_bp.nut_rank_icon "nh_rank",
     Tiefe 3, Groesse RANK_SCALE; x setzt die DLL hinter das Textende (1P) bzw. an die Wellen-Stelle (2P)
  ABC und alles Uebrige bleiben Byte fuer Byte.
v76 (Titel im Kampf, Nutzer: gelb, Mitte unter der Leiste): je Seite eine Kopie der txt_id-Platzierung (Klasse
  script.xcmn_font.smb_font, gleiche Filter) als "nh_title", Tiefe 4, TITLE_DY Pixel tiefer; Text/Farbe/Groesse/x setzt die DLL.
v77 (Nutzer-Bild: Abzeichen-Banner links unter der H-Leiste, Rang rechts daneben, Titel zusaetzlich): ImportAssets2
  "../collect_badge/collect_badge.swf" (wie duel_terms / net_card) und je Seite script.collect_badge.all_nut "nh_badge",
  Tiefe 5, Groesse BADGE_SCALE (Abzeichen ~800 x 150, Mitte = Ursprung); Inhalt setzt die DLL mit CreateDesign.
"""
import hashlib
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.join(HERE, "tools"), r"C:\Users\DEIN_NAME\Desktop\NSUNS4 Engine\work"]
from gfxinfo import header, tags  # noqa: E402
from build_namepl_gfx import tag, matrix  # noqa: E402
from build_duel_terms_gfx import rawtags, place3_class  # noqa: E402

CONN = r"D:\SteamLibrary\steamapps\common\NARUTO X BORUTO Ultimate Ninja STORM CONNECTIONS\data\ui\flash\OTHER"
SRC = os.path.join(CONN, "gauge_net", "gauge_net.gfx")
OUT = os.path.join(HERE, "build", "ui", "flash", "OTHER", "gauge_net", "nh_gaugenet.gfx")

IMPORT_URL = b"../icon_rank_bp/icon_rank_bp.swf"
RANK_CLASS = b"script.icon_rank_bp.nut_rank_icon"
RANK_NAME = b"nh_rank"
RANK_DEPTH = 3
RANK_SCALE = 0.22          # Symbol ~ 200..270 px -> ~ 45..60 px (Name ~ 30 px hoch)
SPRITES = {1: (300.0, 26.0), 2: (-14.0, 26.0)}   # Startlage (x setzt die DLL), y = Textmitte
BADGE_URL = b"../collect_badge/collect_badge.swf"
BADGE_CLASS = b"script.collect_badge.all_nut"
BADGE_NAME = b"nh_badge"
BADGE_DEPTH = 5
BADGE_SCALE = 0.34
BADGE_POS = {1: (81.0, 171.0), 2: (-92.0, 171.0)}
TITLE_DEPTH = 4
TITLE_NAME = b"nh_title"
TITLE_DY = 128.0 - 26.0   # Textmitte auf Hoehe des Rang-Symbols (BH_RANK_Y 128 in der DLL)


def read_matrix(b, off):
    """SWF MATRIX ab Byte off -> (sx, sy, tx, ty, Laenge in Bytes); ohne Drehung"""
    bits = "".join(f"{x:08b}" for x in b[off:off + 40])
    p = 0
    def ub(n):
        nonlocal p
        v = int(bits[p:p + n], 2) if n else 0
        p += n
        return v
    def sb(n):
        v = ub(n)
        return v - (1 << n) if n and v >> (n - 1) else v
    sx = sy = 1.0
    if ub(1):
        n = ub(5); sx = sb(n) / 65536; sy = sb(n) / 65536
    assert ub(1) == 0, "Drehung"
    n = ub(5); tx = sb(n); ty = sb(n)
    return sx, sy, tx, ty, (p + 7) // 8


def title_place(body):
    """PlaceObject3 von txt_id -> gleiche Platzierung als nh_title (Tiefe 4, tiefer)"""
    f1, f2 = body[0], body[1]
    assert f1 & 0x24 == 0x24 and f2 & 0x08, (f1, f2)    # Matrix + Name, Klassenname
    q = 4
    e = body.index(b"\0", q)
    cls = body[q:e]
    q = e + 1
    sx, sy, tx, ty, ml = read_matrix(body, q)
    rest_name = body[q + ml:]
    assert rest_name.startswith(b"txt_id\0"), rest_name[:10]
    tail = rest_name[len(b"txt_id\0"):]
    return (bytes([f1, f2]) + struct.pack("<H", TITLE_DEPTH) + cls + b"\0" +
            matrix(sx, sy, tx, ty + int(round(TITLE_DY * 20))) + TITLE_NAME + b"\0" + tail)


def build():
    orig = open(SRC, "rb").read()
    assert orig[:3] == b"GFX", orig[:3]
    d, p = header(orig)
    out = bytearray(d[:p])
    parts, last_import, done = [], None, set()
    for code, raw_start, q, ln in rawtags(d, p, len(d)):
        body = d[q:q + ln]
        if code == 71:
            assert IMPORT_URL not in body and BADGE_URL not in body
            last_import = len(parts)
        sid = struct.unpack_from("<H", body, 0)[0] if code == 39 else None
        if code == 39 and sid in SPRITES:
            inner, placed = bytearray(body[:4]), False
            title = None
            for c2, r2, q2, l2 in rawtags(d, q + 4, q + ln):
                if c2 in (26, 70):
                    assert struct.unpack_from("<H", d, q2 + (1 if c2 == 26 else 2))[0] not in (RANK_DEPTH, TITLE_DEPTH, BADGE_DEPTH), "Tiefe belegt"
                if c2 == 70 and b"txt_id\0" in d[q2:q2 + l2] and title is None:
                    title = title_place(d[q2:q2 + l2])
                if c2 == 1 and not placed:
                    x, y = SPRITES[sid]
                    inner += place3_class(RANK_DEPTH, RANK_CLASS, RANK_NAME,
                                          matrix(RANK_SCALE, RANK_SCALE, int(round(x * 20)), int(round(y * 20))))
                    assert title is not None
                    inner += tag(70, title)
                    bx, by = BADGE_POS[sid]
                    inner += place3_class(BADGE_DEPTH, BADGE_CLASS, BADGE_NAME,
                                          matrix(BADGE_SCALE, BADGE_SCALE, int(round(bx * 20)), int(round(by * 20))))
                    placed = True
                inner += d[r2:q2 + l2]
            assert placed
            done.add(sid)
            parts.append(tag(39, bytes(inner)))
            continue
        parts.append(d[raw_start:q + ln])
    assert last_import is not None and done == set(SPRITES), (last_import, done)
    parts.insert(last_import + 1, tag(71, IMPORT_URL + b"\0" + b"\x01\x00\x00\x00"))
    parts.insert(last_import + 2, tag(71, BADGE_URL + b"\0" + b"\x01\x00\x00\x00"))
    for x in parts:
        out += x
    struct.pack_into("<I", out, 4, len(out))
    os.makedirs(os.path.dirname(OUT), exist_ok=True)
    open(OUT, "wb").write(out)
    d2, p2 = header(bytes(out))
    found = 0
    for c, q, ln in tags(d2, p2, len(d2)):
        if c == 39 and struct.unpack_from("<H", d2, q)[0] in SPRITES:
            for c2, q2, l2 in tags(d2, q + 4, q + ln):
                found += c2 == 70 and RANK_CLASS in d2[q2:q2 + l2]
                found += 10 * (c2 == 70 and TITLE_NAME + b"\0" in d2[q2:q2 + l2])
                found += 100 * (c2 == 70 and BADGE_CLASS in d2[q2:q2 + l2])
        found += 1000 * (c == 71 and BADGE_URL in d2[q:q + ln])
    assert found == 1222, found
    print("ok", OUT, len(orig), "->", len(out), "md5", hashlib.md5(out).hexdigest())


if __name__ == "__main__":
    build()
