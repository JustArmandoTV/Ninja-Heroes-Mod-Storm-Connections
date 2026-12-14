"""v71: Daten fuer das Menue "Ninjas" (Nutzerwunsch Test v69: alle Charaktere mit Karten, 40 Karten = Erwachen).

Liste = Ninja-Battle-Herausforderer (dll/nh_nb_pool_gen.h, enthaelt alle 15 Kinder). Symbol je Figur wie Connections:
data/spc/player_icon.xfbin (data1) - Eintraege 0x28 Byte ab Body+0x10: +0 Figur-ID, +4 Kostuem, +8 rel. Zeiger Symbol
(z. B. "kks1"); Datei data/ui/flash/OTHER/charicon_s/s_<symbol>.xfbin (data3). Die Item-Liste (start_item) laedt
"../" + Name -> Name "charicon_s/s_<symbol>.xfbin".
Ausgabe dll/nh_ninjas_gen.h: je Pool-Eintrag (gleiche Reihenfolge) Symbol-Datei oder "".
"""
import os
import re
import struct
import sys

HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path[:0] = [os.path.join(HERE, "tools"), r"C:\Users\DEIN_NAME\Desktop\Naruto Storm Impact\tools"]
from cpk_build import CpkBuilder  # noqa: E402

CO = r"D:\SteamLibrary\steamapps\common\NARUTO X BORUTO Ultimate Ninja STORM CONNECTIONS\data"


def cpk(rel):
    p = os.path.join(CO, rel)
    return CpkBuilder(p + ".orig" if os.path.exists(p + ".orig") else p)


def player_icons():
    b = cpk(os.path.join("launch", "data1.cpk"))
    d = b.get("data/spc/player_icon.xfbin")
    b.close()
    B = d.find(struct.pack("<I", 1001))
    ver, n = struct.unpack_from("<II", d, B)
    assert ver == 1001 and 0 < n < 5000, (ver, n)
    out = {}
    for k in range(n):
        e = B + 0x10 + 0x28 * k
        cid, cos = struct.unpack_from("<II", d, e)
        r = struct.unpack_from("<q", d, e + 8)[0]
        name = d[e + 8 + r:d.index(b"\0", e + 8 + r)].decode() if r else ""
        if cos == 0 and cid not in out:
            out[cid] = name
    return out


def pool():
    src = open(os.path.join(HERE, "dll", "nh_nb_pool_gen.h"), encoding="ascii").read()
    return [(int(m.group(1)), m.group(2)) for m in re.finditer(r'\{(\d+), "([0-9a-z]{4})", ', src)]


def roster_extra(pool_codes):
    """v74 (Nutzer nach Test v73b: Ninjas-Liste = alle spielbaren Figuren): Figuren der Connections-Auswahl
    (data/ui/max/select/characterSelectParam.xfbin, Eintraege 0x140: +0 Zeiger Kuerzel+Kostuem, +8 Seite, +0xC Platz)
    ausser den Pool-Figuren, mit Figur-ID (characode) und Namen (playerSettingParam -> messageInfo).
    -> [(id, code, name)] in Auswahl-Reihenfolge (Seite, Platz)."""
    import nb_pool
    b = cpk(os.path.join("launch", "data3.cpk"))
    d = b.get("data/ui/max/select/characterSelectParam.xfbin")
    b.close()
    B = d.find(struct.pack("<I", 1001))
    ver, n = struct.unpack_from("<II", d, B)
    assert ver == 1001 and 100 < n < 2000, (ver, n)
    first = {}
    for k in range(n):
        e = B + 0x10 + 0x140 * k
        r = struct.unpack_from("<q", d, e)[0]
        code = d[e + r:d.index(b"\0", e + r)].decode()[:4]
        pg, sl = struct.unpack_from("<ii", d, e + 8)
        first.setdefault(code, (pg, sl))
    cb = cpk(os.path.join("launch", "data1.cpk"))
    ids = nb_pool.characode(cb)
    names = nb_pool.player_names(cb, nb_pool.messages())
    cb.close()
    out, skip = [], []
    for code, _pos in sorted(first.items(), key=lambda t: t[1]):
        if code in pool_codes:
            continue
        if code not in ids or not names.get(code):
            skip.append(code)
            continue
        out.append((ids[code], code, names[code]))
    return out, skip


def main():
    import nb_pool
    icons = player_icons()
    b = cpk(os.path.join("launch", "data3.cpk"))
    have = set(b.by_path)
    b.close()
    rows, miss = [], []
    pool_rows = pool()
    extra, ex_skip = roster_extra({c for _i, c in pool_rows})
    for cid, code in pool_rows:
        ic = icons.get(cid, "")
        f = "charicon_s/s_%s.xfbin" % ic if ic else ""
        if f and "data/ui/flash/OTHER/" + f not in have:
            f = ""
        if not f:
            miss.append(code)
        rows.append((code, f))
    assert rows and len(miss) < len(rows) // 4, miss
    ex_rows = []
    for cid, code, name in extra:  # v74
        ic = icons.get(cid, "")
        f = "charicon_s/s_%s.xfbin" % ic if ic else ""
        if f and "data/ui/flash/OTHER/" + f not in have:
            f = ""
        if not f:
            miss.append(code)
        ex_rows.append((cid, code, name, f))
    lines = ["/* v71: Symbole fuer das Menue \"Ninjas\" - erzeugt von tools/nh_ninjas.py, nicht von Hand */",
             "/* gleiche Reihenfolge wie nb_pool[] (nh_nb_pool_gen.h); \"\" = kein Symbol gefunden */",
             "#define NJ_ICON_N %d" % len(rows),
             "static const char *const nj_icon[NJ_ICON_N] = {"]
    lines += ['    "%s", /* %s */' % (f, c) for c, f in rows]
    lines.append("};")
    lines += ["/* v74: weitere spielbare Figuren der Connections-Auswahl (nicht im Herausforderer-Pool), Ninjas-Liste",
              "   = nb_pool[0..NB_POOL_N-1] + nj_extra[]; Karten nur als Kampf-Beute */",
              "#define NJ_EXTRA_N %d" % len(ex_rows),
              "static const struct { int id; const char *code; const char *name; const char *icon; } nj_extra[NJ_EXTRA_N] = {"]
    lines += ['    {%d, "%s", %s, "%s"},' % (i, c, nb_pool.c_str(n), f) for i, c, n, f in ex_rows]
    lines.append("};")
    open(os.path.join(HERE, "dll", "nh_ninjas_gen.h"), "w", encoding="ascii", newline="\n").write("\n".join(lines) + "\n")
    print("Ninjas: %d Pool + %d weitere Figuren, ohne Symbol: %s; ausgelassen (keine ID/Name): %s" % (
        len(rows), len(ex_rows), ", ".join(miss) or "keine", ", ".join(ex_skip) or "keine"))
    for c, f in rows[:20]:
        print(" ", c, f)


if __name__ == "__main__":
    main()
