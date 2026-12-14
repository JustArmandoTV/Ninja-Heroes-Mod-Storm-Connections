"""Erzeugt dll/nh_items_gen.h: die Storm-4-Items fuer die Ninja-Heroes-Item-Liste (start_item.gfx).

Quelle Items: Connections data/duel/ItemInfo.bin.xfbin (launch/data1.cpk), nur Kennungen aus Storm 4s ItemInfo
(launch/dataRegion.cpk, data/duel/WIN64/ItemInfo.bin.xfbin).
Quelle Texte (v43): Storm 4s deutsche Nachrichtendatei work/msg_ger/messageInfo. Connections kennt die Storm-4-Itemtexte
nicht (Test v42: alle Namen/Reiter leer) -> Texte werden als UTF-8 fest in die DLL geschrieben.

Regeln wie Storm 4 (NSUNS4.exe, Item-Liste "startItemMenu"):
  Ueberschriften 0x62e11b: item_list_012 (b), shop_035 (b), shop_117 (b), item_list_023 (b), c_bat_633 (a)
  Reiter 1 Verbrauch (0x62d884): Art 2.  Reiter 2 Wertvoll (0x62d164): Art 1 (und 3, gibt es nicht).
  Reiter 3 Material (0x62d580): Art 4.   Art 0 (Kampf-Items) stehen in Storm 4 NICHT in der Item-Liste.
  Name = Feld a des Schluessels, Beschreibung = Feld b (0xab93d0 / 0xab9320).
  Material-Beschreibung = c_bat_613 (b) mit <string 1 /> = Form, <string 2 /> = Metall (0xab9600).
    Form  (Spalte-1): c_bat_665, c_bat_663, c_bat_664, c_bat_666 (a); Spalte 5: c_syu_00 (b)
    Metall ((m48-600)/10 - 1): c_bat_662, c_bat_661, c_bat_660, c_bat_659 (a)
  Bild (0x73340c): Art 2 nach m48: 0 up_atk1, 1 up_dif1, 2 up_ckr1, 4 up_sts2, 5 up_atk1; Art 1 key_item;
    Art 4 Datei icon_item2/mtr_<(m48-600)/10>_<Spalte>.xfbin (isFileName).

Satz (0x78 Bytes ab 0x128, Anzahl bei 0x11c; Zeichenketten = relative 64-Bit-Zeiger ab Feldposition):
  +00 Kennung  +08 Nummer  +10 Nachrichten-Schluessel  +28 Art (0 Kampf, 1 wichtig/Brief, 2 Verbrauch, 4 Material,
  6 Geld)  +30 Kaufpreis, Verkaufspreis  +48 Wirkung/Material (6R1.., Spalte)
Reiter-Wert 0 = nicht in der Liste (nur Besitz/Speicherdatei, z. B. Startpaket-Kampf-Items).
"""
import os
import re
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "tools"))
sys.path.insert(0, r"C:\Users\DEIN_NAME\Desktop\Naruto Storm Impact\tools")
sys.path.insert(0, r"C:\Users\DEIN_NAME\Desktop\NSUNS4 Engine\work")
from cpk_build import CpkBuilder  # noqa: E402
from msginfo import MessageInfo  # noqa: E402
from gfxinfo import header, tags  # noqa: E402

CONN = r"D:\SteamLibrary\steamapps\common\NARUTO X BORUTO Ultimate Ninja STORM CONNECTIONS\data"
S4 = r"C:\Program Files (x86)\Steam\steamapps\common\NARUTO SHIPPUDEN Ultimate Ninja STORM 4\data"
S4_MSG = r"C:\Users\DEIN_NAME\Desktop\NSUNS4 Engine\work\msg_ger\messageInfo"
ICON_ITEM = [os.path.join(CONN, r"ui\flash\OTHER\icon_item\icon_item.gfx"),  # wird von start_item importiert
             os.path.join(S4, r"ui\flash\OTHER\icon_item\icon_item.gfx")]
OUT = os.path.join(HERE, "dll", "nh_items_gen.h")

EXPEND_LABEL = {0: "up_atk1", 1: "up_dif1", 2: "up_ckr1", 4: "up_sts2", 5: "up_atk1"}
SHAPE_KEYS = ["c_bat_665", "c_bat_663", "c_bat_664", "c_bat_666"]  # Feld a; Spalte 5 -> c_syu_00 Feld b
METAL_KEYS = ["c_bat_662", "c_bat_661", "c_bat_660", "c_bat_659"]  # Feld a
SPECIAL_DESC = {"EVENT_ITEM_310", "EVENT_ITEM_311", "EVENT_ITEM_317", "EVENT_ITEM_321", "EVENT_ITEM_324",
                "EVENT_ITEM_325"}  # Storm 4 haengt dort einen zweiten Text an - nicht unterstuetzt
HEADINGS = [("NH_TXT_ITEM", "item_list_012", 1), ("NH_TXT_NUM", "shop_035", 1), ("NH_TXT_USE", "shop_117", 1),
            ("NH_TXT_IMP", "item_list_023", 1), ("NH_TXT_MAT", "c_bat_633", 0)]


def nh_crc(k):
    """CRC-32 nicht gespiegelt, Polynom 0x04c11db7 (wie 0x127c020 / nh_crc in der DLL)."""
    c = 0xffffffff
    for ch in k.encode():
        c ^= ch << 24
        for _ in range(8):
            c = ((c << 1) ^ 0x04c11db7) & 0xffffffff if c & 0x80000000 else (c << 1) & 0xffffffff
    return c ^ 0xffffffff


def records(d):
    n = struct.unpack_from("<I", d, 0x11c)[0]
    assert struct.unpack_from("<I", d, 0x118)[0] == 1002 and struct.unpack_from("<Q", d, 0x120)[0] == 8

    def s(r, o):
        v = struct.unpack_from("<Q", d, r + o)[0]
        if v in (0, 0xffffffffffffffff):
            return None
        a = r + o + v
        return d[a:d.index(b"\0", a)].decode("utf-8")
    for k in range(n):
        r = 0x128 + 0x78 * k
        yield {"id": s(r, 0), "num": struct.unpack_from("<i", d, r + 8)[0], "key": s(r, 0x10),
               "cat": struct.unpack_from("<i", d, r + 0x28)[0], "buy": struct.unpack_from("<i", d, r + 0x30)[0],
               "sell": struct.unpack_from("<i", d, r + 0x34)[0], "m48": struct.unpack_from("<ii", d, r + 0x48),
               "effect": s(r, 0x58) if struct.unpack_from("<q", d, r + 0x58)[0] > 0 else None}


def frame_labels(path, cls=b"script.icon_item.nut_icon_item"):
    d = open(path, "rb").read()
    _, p = header(d)
    sid, labels = None, {}
    for code, q, ln in tags(d, p, len(d)):
        if code == 76:
            n, o = struct.unpack_from("<H", d, q)[0], q + 2
            for _ in range(n):
                cid = struct.unpack_from("<H", d, o)[0]
                e = d.index(b"\0", o + 2)
                if d[o + 2:e] == cls:
                    sid = cid
                o = e + 1
        if code == 39:
            s = struct.unpack_from("<H", d, q)[0]
            labels[s] = {d[q2:d.index(b"\0", q2)].decode() for c2, q2, l2 in tags(d, q + 4, q + ln) if c2 == 43}
    assert sid is not None, path
    return labels[sid]


def c_str(s):
    """UTF-8 als C-Zeichenkette: druckbares ASCII direkt, sonst 3-stellige Oktalfolgen (kein Hex-Ueberlauf, keine ??-Trigraphen)."""
    out = []
    for b in s.encode("utf-8"):
        out.append(chr(b) if 0x20 <= b < 0x7f and chr(b) not in '"\\?' else "\\%03o" % b)
    return '"' + "".join(out) + '"'


def c_unstr(lit):
    """Gegenprobe zu c_str."""
    assert lit[0] == lit[-1] == '"'
    b, i = bytearray(), 1
    while i < len(lit) - 1:
        if lit[i] == "\\":
            b.append(int(lit[i + 1:i + 4], 8)); i += 4
        else:
            b.append(ord(lit[i])); i += 1
    return b.decode("utf-8")


def main():
    msg = MessageInfo(open(S4_MSG, "rb").read())
    by_crc = {}
    for i in range(msg.count):
        c, a, b = msg.get(i)
        by_crc.setdefault(c, (a or "", b or ""))

    def txt(key, field):  # field 0 = a (Name), 1 = b (Text)
        return by_crc.get(nh_crc(key), ("", ""))[field]

    labels_ok = set.intersection(*(frame_labels(p) for p in ICON_ITEM))
    co = CpkBuilder(os.path.join(CONN, "launch", "data1.cpk")).get("data/duel/ItemInfo.bin.xfbin")
    s4 = CpkBuilder(os.path.join(S4, "launch", "dataRegion.cpk")).get("data/duel/WIN64/ItemInfo.bin.xfbin")
    s4_ids = set(re.findall(rb"(?:BATTLE_ITEM|EXPEND_ITEM_|EVENT_ITEM_|LETTER_ITEM_|COSTUME_MATERIAL_)\d+", s4))
    template = txt("c_bat_613", 1)
    assert "<string 1 />" in template and "<string 2 />" in template, template
    rows, dropped = [], []
    for r in records(co):
        if not r["id"] or r["id"].encode() not in s4_ids:
            continue
        cat, m48, col = r["cat"], r["m48"][0], r["m48"][1]
        name, desc, icon, icon_file = txt(r["key"], 0), txt(r["key"], 1), "", ""
        if not name:
            dropped.append(r["id"] + " (" + r["key"] + ", kein Storm-4-Name)")
            continue
        if cat == 2:
            tab, icon = 1, EXPEND_LABEL.get(m48, "")
        elif cat == 1:
            tab, icon = 2, "key_item"
            assert r["id"] not in SPECIAL_DESC, r["id"]
        elif cat == 4:
            R = (m48 - 600) // 10
            if r["id"] in {"COSTUME_MATERIAL_%03d" % k for k in range(21, 26)} or not (1 <= R <= 4 and 1 <= col <= 5):
                dropped.append(r["id"] + " (Sondermaterial)")
                continue
            tab = 3
            icon = icon_file = "icon_item2/mtr_%d_%d.xfbin" % (R, col)
            shape = txt("c_syu_00", 1) if col == 5 else txt(SHAPE_KEYS[col - 1], 0)
            metal = txt(METAL_KEYS[R - 1], 0)
            # Gegenprobe Tabellen: "Bronze-Kunai" <- Bronze/Kunai, "Silber-Schrift" <- Vollsilber/Schriftrolle
            assert shape and metal and shape[:6] in name and name.startswith(metal.replace("Voll", "").capitalize()), \
                (r["id"], name, shape, metal)
            desc = template.replace("<string 1 />", shape).replace("<string 2 />", metal)
        elif cat == 0:
            tab = 0  # Kampf-Item: wie Storm 4 nicht in der Item-Liste
        else:
            dropped.append(r["id"] + " (Art %d)" % cat)
            continue
        if tab:
            assert desc and "<string" not in desc, (r["id"], desc)
            assert icon_file or icon in labels_ok, (r["id"], icon)
        rows.append({"r": r, "tab": tab, "icon": icon, "file": icon_file, "name": name, "desc": desc})
    heads = [(sym, txt(key, field)) for sym, key, field in HEADINGS]
    for sym, s in heads:
        assert s, sym
    by_tab = {t: sum(1 for x in rows if x["tab"] == t) for t in (0, 1, 2, 3)}
    lines = ["/* Erzeugt von build_items.py - nicht von Hand aendern. Storm-4-Items (Connections ItemInfo) mit",
             "   Storm-4-Texten (deutsch, UTF-8). tab: 1 Verbrauch, 2 Wertvoll, 3 Material, 0 = nicht in der Liste. */",
             "typedef struct { const char *id, *key, *icon, *file, *name, *desc; int16_t num; uint8_t tab; "
             "int32_t buy, sell; } NhItem;"]
    for sym, s in heads:
        lines.append("#define %s %s" % (sym, c_str(s)))
    lines.append("static const NhItem NH_ITEMS[] = {")
    for x in rows:
        r = x["r"]
        lines.append('    {"%s", "%s", "%s", "%s", %s, %s, %d, %d, %d, %d},' % (
            r["id"], r["key"], x["icon"], x["file"], c_str(x["name"]), c_str(x["desc"]), r["num"], x["tab"],
            r["buy"], r["sell"]))
    lines.append("};")
    lines.append("#define NH_ITEM_COUNT ((int)(sizeof NH_ITEMS / sizeof NH_ITEMS[0]))")
    src = "\n".join(lines) + "\n"
    # Gegenprobe: jede Zeichenkette kommt unveraendert zurueck
    for x in rows:
        assert c_unstr(c_str(x["name"])) == x["name"] and c_unstr(c_str(x["desc"])) == x["desc"]
    for sym, s in heads:
        assert c_unstr(c_str(s)) == s
    with open(OUT, "w", encoding="ascii", newline="\n") as f:
        f.write(src)
    print("ok", OUT, len(rows), "Items, Reiter:", by_tab)
    print("Ueberschriften:", ", ".join("%s=%r" % h for h in heads))
    print("weggelassen:", len(dropped), dropped)


if __name__ == "__main__":
    main()
