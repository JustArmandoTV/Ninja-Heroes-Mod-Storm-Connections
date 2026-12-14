"""Baut map_sm.gfx (Storm-4-Minimap, in Connections unbenutzt) fuer den Ninja-Heroes-Hub.

Storm 4 hat zu map_sm eine Steuerklasse in der EXE, die dem Flash Hilfsfunktionen (Function-Variablen von all_nut:
GetMiniMapScale, GetDircOnMap, GetRotateMapPosX/Y, ...) gibt. Connections hat diese Klasse nicht mehr – ein Aufruf
einer leeren Function-Variable bricht die AS-Methode ab (Karte bliebe unsichtbar). Darum zwei kleine Aenderungen,
Grafik und Ablauf bleiben nativ:

  1. SplitMiddleMapParam.IsSplitStage(name) -> immer false
     Konoha (sa70) ist in Storm 4 eine "geteilte" Stage, deren Massstab aus GetMiniMapScale (EXE) kommt. Ohne Teilung
     rechnet OnLoaded den Massstab selbst: |(Bildbreite, Bildhoehe)| / SetStageLt2RbLength(...).
  2. all_nut.SetPlayerDirc(a, b): Pfeil-Drehung = a (Grad, fertig von der DLL berechnet) statt GetDircOnMap(...)

Nutzung: python build_map_sm.py [--noop]
"""
import os
import shutil
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, r"C:\Users\DEIN_NAME\Desktop\NSUNS4 Engine\work")
sys.path.insert(0, HERE)  # eigenes build_modesel.py vor work/build_modesel.py
from avm2abc import ABC  # noqa: E402
from gfxinfo import header, tags  # noqa: E402
from build_modesel import mn_operands, replace_same_len, u30  # noqa: E402

GAME_GFX = r"D:\SteamLibrary\steamapps\common\NARUTO X BORUTO Ultimate Ninja STORM CONNECTIONS\data\ui\flash\OTHER\map_sm\map_sm.gfx"
ORIG = os.path.join(HERE, "original", "map_sm.gfx")
OUT = os.path.join(HERE, "build", "ui", "flash", "OTHER", "map_sm", "map_sm.gfx")

GETLOCAL0, GETLOCAL1, PUSHSCOPE, PUSHFALSE, RETURNVALUE = 0xd0, 0xd1, 0x30, 0x27, 0x48
GETPROP, SETPROP = 0x66, 0x61
PUSHTRUE, INITPROP, CALLPROPVOID = 0x26, 0x68, 0x4f


# v68 (Test v67, Nutzer: Leiste oben rechts "C" an der Minimap soll weg): all_nut (Sprite 62) Tiefe 66 = unbenannte
# Wolke script.xct_cld.nut_cld3 mit Tastensymbol (smb_cld_8.all_icon2) -> Platzierungen dieser Tiefe entfernen (kein
# AS-Name, also kein Verweis). Leiste unten links (all_quest, Schriftrolle + "T") hat einen AS-Namen -> bleibt im Film,
# die DLL setzt sie auf Groesse 0.
MAP_ROOT_SPRITE = 62
DROP_DEPTHS = {66}


def drop_depths(d, q, ln, depths):
    from build_duel_terms_gfx import rawtags
    body = bytearray(d[q:q + 4])  # Sprite-ID + Bildanzahl
    dropped = 0
    for c2, r2, q2, l2 in rawtags(d, q + 4, q + ln):
        dep = None
        if c2 == 26:
            dep = struct.unpack_from("<H", d, q2 + 1)[0]
        elif c2 == 70:
            dep = struct.unpack_from("<H", d, q2 + 2)[0]
        elif c2 == 28:
            dep = struct.unpack_from("<H", d, q2)[0]
        if dep in depths:
            dropped += 1
            continue
        body += d[r2:q2 + l2]
    assert dropped >= 1, "Tiefe nicht gefunden"
    print("  all_nut: %d Platzierungen der Tiefe(n) %s entfernt" % (dropped, sorted(depths)))
    return struct.pack("<HI", (39 << 6) | 0x3f, len(body)) + bytes(body)


def method_of(a, cls, name):
    inst = next(i for i in a.instances if a.mn(i["name"]) == cls)
    for t in inst["traits"]:
        if (t["kind"] & 0x0f) == 1 and a.mn(t["name"]).split("::")[-1] == name:
            return t["data"]["method"]
    raise KeyError(cls + "." + name)


def patch_abc(a):
    # 1. IsSplitStage -> false
    b = a.body_of(method_of(a, "script.map_sm::SplitMiddleMapParam", "IsSplitStage"))
    assert not b["exc"]
    b["code"] = bytes([GETLOCAL0, PUSHSCOPE, PUSHFALSE, RETURNVALUE])
    b["max_stack"] = max(b["max_stack"], 1)

    # 2. SetPlayerDirc: m_player.rotation = GetDircOnMap(...)  ->  m_player.rotation = a
    b = a.body_of(method_of(a, "script.map_sm::all_nut", "SetPlayerDirc"))
    code = b["code"]
    M = mn_operands(a, code)
    start = bytes([GETLOCAL0, GETPROP]) + u30(M["m_player"]) + bytes([GETLOCAL0, GETLOCAL1, GETLOCAL0, GETPROP]) + \
        u30(M["m_xRightVector"])
    end = bytes([SETPROP]) + u30(M["rotation"])
    p = code.index(start)
    q = code.index(end, p) + len(end)
    assert code.count(start) == 1 and u30(M["GetDircOnMap"]) in code[p:q]
    new = bytes([GETLOCAL0, GETPROP]) + u30(M["m_player"]) + bytes([GETLOCAL1, SETPROP]) + u30(M["rotation"])
    b["code"] = replace_same_len(code, p, code[p:q], new)
    print("SetPlayerDirc: Drehung direkt (Bytes %d..%d)" % (p, q))

    # 3. RequestLoadMiniMap: m_isPermitJump = true; InitJumpList()  ->  m_isPermitJump = false
    #    InitJumpList (Schnellreise-Liste der Storm-4-Karte) ruft GetPlaceName/GetMiniMapScale (EXE-Funktionen, fehlen)
    #    -> Ausnahme bricht RequestLoadMiniMap VOR addEventListener(COMPLETE, OnLoaded) ab -> m_isLoaded bleibt false,
    #    Karte wird nie skaliert/verschoben (Test v32: nur die leere obere linke Bildecke zu sehen).
    b = a.body_of(method_of(a, "script.map_sm::all_nut", "RequestLoadMiniMap"))
    code = b["code"]
    M = mn_operands(a, code)
    old = bytes([GETLOCAL0, PUSHTRUE, INITPROP]) + u30(M["m_isPermitJump"]) + bytes([GETLOCAL0, CALLPROPVOID]) + \
        u30(M["InitJumpList"]) + bytes([0])
    assert code.count(old) == 1
    p = code.index(old)
    new = bytes([GETLOCAL0, PUSHFALSE, INITPROP]) + u30(M["m_isPermitJump"])
    b["code"] = replace_same_len(code, p, old, new)
    print("RequestLoadMiniMap: ohne InitJumpList (Bytes %d..%d)" % (p, p + len(old)))


def main():
    os.makedirs(os.path.dirname(ORIG), exist_ok=True)
    if not os.path.exists(ORIG):
        shutil.copy2(GAME_GFX, ORIG)
    d = open(ORIG, "rb").read()
    assert d[:3] == b"GFX"
    _, p = header(d)
    out = bytearray(d[:p])
    pos = p
    for code, q, ln in tags(d, p, len(d)):
        if code == 82:
            payload = d[q:q + ln]
            name_end = payload.index(b"\0", 4)
            pre, abc_bytes = payload[:name_end + 1], payload[name_end + 1:]
            a = ABC.parse(abc_bytes)
            assert a.serialize() == abc_bytes
            if "--noop" not in sys.argv:
                patch_abc(a)
            new = a.serialize()
            assert ABC.parse(new).serialize() == new
            payload = pre + new
            out += struct.pack("<HI", (code << 6) | 0x3f, len(payload)) + payload
        elif code == 39 and struct.unpack_from("<H", d, q)[0] == MAP_ROOT_SPRITE and "--noop" not in sys.argv:
            out += drop_depths(d, q, ln, DROP_DEPTHS)
        else:
            out += d[pos:q + ln]
        pos = q + ln
    out += d[pos:]
    struct.pack_into("<I", out, 4, len(out))
    if "--noop" in sys.argv:
        assert bytes(out) == d, "Noop-Build nicht identisch"
        print("noop identisch")
        return
    os.makedirs(os.path.dirname(OUT), exist_ok=True)
    open(OUT, "wb").write(out)
    print("ok", len(d), "->", len(out))


if __name__ == "__main__":
    main()
