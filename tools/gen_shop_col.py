"""v49: Bandai-Warenhaus (Storm 4 sa70g) - Kollision + Tueren fuer den Freilauf -> dll/nh_shop_col.h

Quelle: Storm 4 sim/stage2.cpk
  data/stage/sa70g.xfbin: Innenraum (Storm-4-Ortsname map_telop_029 "Bandai-Warenhaus", advUiMapNameParam).
    Kollision = EIN nuccChunkModelHit "sa70g_hit_hit001" im aelteren Format der Innenraeume (BE): u32 Netze,
    u32 Dreiecke, je Netz u32 Anzahl, u32 Flags, dann Anzahl * 9 float (ohne die zwei Zusatzwerte von sa70a).
    Netz 0x10003467 = Boden (32, z = 2), 0x00e104e1 = Waende/Decke (68). Wurzel sa70g / sa70g_hit = Einheitslage.
    Tuer: sa70g_from_sa70a_area04 (Erscheinen beim Hereinkommen), sa70g_to_sa70a_area04 (Ausgang).
  data/stage/sa70a.xfbin: Konoha-Tuer im Gebiet 04 = Anker sa70a_dmy_area04 + sa70a_area04_to_sa70g (Eingang) /
    sa70a_area04_from_sa70g (Erscheinen beim Rauskommen).
Blickrichtung beim Erscheinen = von der Tuer weg (from - to), Grad wie die DLL (atan2(dy, dx)).
Der Laden laeuft als eigene Stand-Demo-Szene (Stage STAGE_SA70G, Versatz 0) -> Weltlage = Lage in der Datei.
Nutzung: python tools/gen_shop_col.py   (build_hub.py nutzt doors() fuer das Laden-Skript)
"""
import math
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, r"C:\Users\DEIN_NAME\Desktop\Naruto Storm Impact\tools")
from cpk_build import CpkBuilder  # noqa: E402
from xfbin_lib import Xfbin  # noqa: E402
import gen_konoha_col as gk  # noqa: E402

S4 = gk.S4
OUT_H = os.path.join(HERE, "..", "dll", "nh_shop_col.h")
SHOP = "sa70g"
SHOP_STAGE = "STAGE_SA70G"
SHOP_FILE = "data/stage/sa70g.xfbin"
KONOHA_AREA = "area04"


def hits_interior(d, x):
    """aelteres ModelHit-Format der Innenraeume -> [(flags, 9 float)]"""
    out = []
    for pg in x.pages:
        for (t, _pa, _na, pos, size) in pg["chunks"]:
            if t != "nuccChunkModelHit":
                continue
            b = d[pos + 12:pos + 12 + size]
            nm, tot = struct.unpack_from(">II", b, 0)
            o, n0 = 8, len(out)
            for _ in range(nm):
                cnt, fl = struct.unpack_from(">II", b, o)
                o += 8
                v = struct.unpack_from(">%df" % (cnt * 9), b, o)
                o += cnt * 36
                out += [(fl, v[i:i + 9]) for i in range(0, cnt * 9, 9)]
            assert o == len(b) and len(out) - n0 == tot, (o, len(b), len(out) - n0, tot)
    return out


def _one(C, name):
    lst = C[name]
    assert len(lst) == 1, (name, lst)
    return lst[0]


def _yaw(frm, to):
    return math.degrees(math.atan2(frm[1] - to[1], frm[0] - to[0]))


def load():
    b = CpkBuilder(os.path.join(S4, "sim", "stage2.cpk"))
    shop, konoha = b.get(SHOP_FILE), b.get("data/stage/sa70a.xfbin")
    b.close()
    xs, xk = Xfbin.parse(shop), Xfbin.parse(konoha)
    Cs, Ck = gk.coords(shop, xs), gk.coords(konoha, xk)
    for n in (SHOP, SHOP + "_hit"):
        assert gk.is_identity(_one(Cs, n)), n
    hit, _ = gk.clump_coords(shop, xs, SHOP + "_hit")
    assert [p for _n, p in hit] == [-1, 0, 0], hit  # Tueren haengen direkt an der Einheits-Wurzel
    s_from, s_to = _one(Cs, SHOP + "_from_sa70a_" + KONOHA_AREA)[0], _one(Cs, SHOP + "_to_sa70a_" + KONOHA_AREA)[0]
    anc, r, sc = _one(Ck, "sa70a_dmy_" + KONOHA_AREA)
    assert all(abs(v) < 0.01 for v in r) and all(abs(v - 1) < 1e-4 for v in sc)
    k_hit, _ = gk.clump_coords(konoha, xk, "sa70a_%s_hit" % KONOHA_AREA)
    assert any(gk.is_identity(t) for t in Ck["sa70a_%s_hit" % KONOHA_AREA])
    k_from = [a + v for a, v in zip(anc, _one(Ck, "sa70a_%s_from_%s" % (KONOHA_AREA, SHOP))[0])]
    k_to = [a + v for a, v in zip(anc, _one(Ck, "sa70a_%s_to_%s" % (KONOHA_AREA, SHOP))[0])]
    doors = dict(konoha_to=tuple(k_to), konoha_from=tuple(k_from), konoha_yaw=_yaw(k_from, k_to),
                 shop_to=tuple(s_to), shop_from=tuple(s_from), shop_yaw=_yaw(s_from, s_to))
    return hits_interior(shop, xs), doors


def doors():
    return load()[1]


def spawn():
    """Erscheinungspunkt im Laden (x, y, Bodenhoehe, Blick) - fuer das Laden-Skript (build_hub.py)."""
    tris, dr = load()
    G = [v for _f, v in tris if gk.normal(v)[1] > 1e-6 and gk.normal(v)[0][2] / gk.normal(v)[1] > 0.7]
    x, y, _z = dr["shop_from"]
    g = gk.ground_at(G, x, y, 100)
    assert g is not None, (x, y)
    return x, y, g, dr["shop_yaw"]


def main():
    tris, dr = load()
    G, W, Cm = [], [], []
    for _f, v in tris:
        n, ln = gk.normal(v)
        if ln < 1e-6:
            continue
        nz = n[2] / ln
        if nz > 0.7 and ln / 2 > 1.0:
            G.append(v)
        elif abs(nz) < 0.7:
            W.append(v)
        Cm.append(v)  # Kamera: Waende + Decke
    assert len(G) == 32 and len(W) >= 30 and len(Cm) == 100, (len(G), len(W), len(Cm))
    # Kamera-Kasten: Raum = Waende oberhalb der Tuerhoehe (z > 200, ohne Tuer-Gang); die Tueroeffnung (y = -705,
    # z 0..200) hat keine Kamera-Flaeche -> ohne Kasten fuhr die Kamera durch die Tuer hinter die Strassen-Kulisse
    up = [v for v in W if max(v[2], v[5], v[8]) > 250]
    box = (min(min(v[0], v[3], v[6]) for v in up), min(min(v[1], v[4], v[7]) for v in up),
           max(max(v[0], v[3], v[6]) for v in up), max(max(v[1], v[4], v[7]) for v in up))
    assert box[2] - box[0] > 300 and box[3] - box[1] > 400 and box[1] <= dr["shop_from"][1] <= box[3], box
    # Pruefungen: Boden an beiden Tuerpunkten und am Ladentisch-Bereich, keine Wand zwischen Erscheinen und Ausgang
    for p in (dr["shop_from"], dr["shop_to"], (0, -200), (300, 0)):
        g = gk.ground_at(G, p[0], p[1], 100)
        assert g is not None and abs(g - 2) < 0.5, (p, g)
    print("Laden %s: Boden %d, Waende %d, Kamera %d Dreiecke" % (SHOP, len(G), len(W), len(Cm)))
    print("Tueren: Konoha Eingang (%.0f, %.0f, %.0f), raus (%.0f, %.0f, %.0f) Blick %.0f | Laden rein (%.0f, %.0f, %.0f) "
          "Blick %.0f, Ausgang (%.0f, %.0f, %.0f)" % (dr["konoha_to"] + dr["konoha_from"] + (dr["konoha_yaw"],) +
                                                      dr["shop_from"] + (dr["shop_yaw"],) + dr["shop_to"]))
    f_ = gk.fmt
    lines = ["/* GENERIERT von tools/gen_shop_col.py - nicht von Hand aendern.",
             "   Storm 4 %s.xfbin (Bandai-Warenhaus, %s, Versatz 0): Kollision in Weltkoordinaten (cm, z oben)" % (SHOP, SHOP_STAGE),
             "   und Tueren (Konoha: sa70a_dmy_%s + sa70a_%s_to/from_%s; Laden: %s_to/from_sa70a_%s). */"
             % (KONOHA_AREA, KONOHA_AREA, SHOP, SHOP, KONOHA_AREA),
             "#ifndef NH_SHOP_COL_H", "#define NH_SHOP_COL_H",
             "#define NH_SHOP_GROUND_N %d" % len(G), "#define NH_SHOP_WALL_N %d" % len(W), "#define NH_SHOP_CAM_N %d" % len(Cm)]
    for k, v in (("KONOHA_TO", dr["konoha_to"]), ("KONOHA_FROM", dr["konoha_from"]), ("SHOP_TO", dr["shop_to"]),
                 ("SHOP_FROM", dr["shop_from"])):
        lines.append("#define NH_DOOR_%s_X %s\n#define NH_DOOR_%s_Y %s\n#define NH_DOOR_%s_Z %s" % (k, f_(v[0]), k, f_(v[1]), k, f_(v[2])))
    lines += ["#define NH_SHOP_CAMBOX_%s %s" % (k, f_(v)) for k, v in zip(("MINX", "MINY", "MAXX", "MAXY"), box)]
    lines[-1] += " /* Raum (Waende ueber Tuerhoehe): Kamera bleibt drin */"
    lines.append("#define NH_DOOR_KONOHA_YAW %s /* beim Rauskommen: von der Tuer weg */" % f_(dr["konoha_yaw"]))
    lines.append("#define NH_DOOR_SHOP_YAW %s   /* beim Hereinkommen: in den Laden */" % f_(dr["shop_yaw"]))
    for name, arr in (("nh_shop_ground", G), ("nh_shop_wall", W), ("nh_shop_cam", Cm)):
        lines.append("static const float %s[%d][9] = {" % (name, len(arr)))
        for v in arr:
            lines.append("    {" + ", ".join(f_(c) for c in v) + "},")
        lines.append("};")
    lines.append("#endif")
    with open(OUT_H, "w", newline="\n") as f:
        f.write("\n".join(lines) + "\n")
    print("geschrieben:", os.path.normpath(OUT_H))


if __name__ == "__main__":
    main()
