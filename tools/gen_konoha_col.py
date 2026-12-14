"""Kollisionsdaten fuer den Freilauf in Storm-4-Konoha (SA70A) erzeugen -> dll/nh_konoha_col.h

Quelle: Storm 4 sim/stage2.cpk -> data/stage/sa70a.xfbin, Chunks nuccChunkModelHit (big endian):
  u32 netz_anzahl, u32 dreiecke_gesamt, je Netz: u32 anzahl, u32 flags, u32, u32, dann anzahl * 3 Ecken * (x, y, z).
  Je Gebiet vier Arten: <gebiet>_hit_ground (begehbar), _hit_chara (Waende fuer Figuren), _hit_camera, _hit_shadow.
  Gebiet 02 hat keine eigenen Daten (die von Gebiet 01 reichen bis y = 16 040).
Lage: jedes Gebiet haengt am Koordinatenpunkt sa70a_dmy_areaNN (nuccChunkCoord, 42 Byte: Position, Drehung in Grad,
  Skalierung), z. B. area03 = (0, 24000, -375). Weltkoordinate = Anker + lokale Ecke (Drehung 0, Skalierung 1 - geprueft).
Ausgabe: Dreiecke in Weltkoordinaten (cm, z oben), je Art ein Feld float[n][9].
  Boden: alle mit Grundflaeche > 1 cm^2; Waende: chara-Dreiecke mit |nz| < 0.7 (steil); Kamera: alle camera-Dreiecke.
Zusaetzlich: Pruefpunkte (x, y, zmax, erwarteter Boden) fuer den Offline-Test der C-Bodenabfrage.
Nutzung: python tools/gen_konoha_col.py
"""
import math
import os
import random
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, r"C:\Users\DEIN_NAME\Desktop\Naruto Storm Impact\tools")
from cpk_build import CpkBuilder  # noqa: E402
from xfbin_lib import Xfbin  # noqa: E402

S4 = r"C:\Program Files (x86)\Steam\steamapps\common\NARUTO SHIPPUDEN Ultimate Ninja STORM 4\data"
OUT_H = os.path.join(HERE, "..", "dll", "nh_konoha_col.h")
OUT_TEST = os.path.join(HERE, "..", "dll", "nh_konoha_col_test.h")
AREAS = ("area01", "area02", "area03", "area04", "area05")


def coords(d, x):
    out = {}
    for pg in x.pages:
        for (t, pa, na, pos, size) in pg["chunks"]:
            if t == "nuccChunkCoord":
                assert size == 42, (na, size)
                v = struct.unpack_from(">10f", d, pos + 12)
                out.setdefault(na, []).append((v[0:3], v[3:6], v[6:9]))
    return out


def clump_coords(d, x, clump_name):
    """Koordinatenpunkte (Name, Eltern-Index) eines Clumps."""
    for pg in x.pages:
        refs = x.page_refs(pg)
        for (t, pa, na, pos, size) in pg["chunks"]:
            if t == "nuccChunkClump" and na == clump_name:
                b = d[pos + 12:pos + 12 + size]
                n = struct.unpack_from(">H", b, 4)[0]
                par = struct.unpack_from(">%dh" % n, b, 8)
                idx = struct.unpack_from(">%dI" % n, b, 8 + 2 * n)
                return [(refs[i][2], par[k]) for k, i in enumerate(idx)], pa
    raise KeyError(clump_name)


def model_hits(d, x):
    out = {}
    for pg in x.pages:
        for (t, pa, na, pos, size) in pg["chunks"]:
            if t != "nuccChunkModelHit":
                continue
            b = d[pos + 12:pos + 12 + size]
            nm, tot = struct.unpack_from(">II", b, 0)
            o, s, tris = 8, 0, []
            for _ in range(nm):
                cnt, flags, _a, _b = struct.unpack_from(">IIII", b, o)
                o += 16
                v = struct.unpack_from(">%df" % (cnt * 9), b, o)
                o += cnt * 36
                tris += [(flags, v[i:i + 9]) for i in range(0, cnt * 9, 9)]
                s += cnt
            assert o == len(b) and s == tot, (na, o, len(b), s, tot)
            out[na] = tris
    return out


def is_identity(tr):
    (p, r, sc) = tr
    return all(abs(v) < 0.01 for v in p) and all(abs(v) < 0.01 for v in r) and all(abs(v - 1) < 1e-4 for v in sc)


def load():
    b = CpkBuilder(os.path.join(S4, "sim", "stage2.cpk"))
    d = b.get("data/stage/sa70a.xfbin")
    b.close()
    x = Xfbin.parse(d)
    C = coords(d, x)
    # Anker der Gebiete
    dmy, _ = clump_coords(d, x, "sa70a_dmy")
    names = [n for n, _p in dmy]
    assert names[0] == "sa70a_dmy" and all(p in (-1, 0) for _n, p in dmy), dmy
    assert len(C["sa70a_dmy"]) == 1 and is_identity(C["sa70a_dmy"][0])
    anchor = {}
    for a in AREAS:
        lst = C["sa70a_dmy_" + a]
        assert len(lst) == 1, a
        p, r, sc = lst[0]
        assert all(abs(v) < 0.01 for v in r) and all(abs(v - 1) < 1e-4 for v in sc), (a, r, sc)
        anchor[a] = tuple(p)  # exakte float-Werte wie im Spiel
    # Hit-Clumps: Wurzel und ground/chara/camera/shadow muessen Einheitslage haben (sonst waere Weltlage falsch)
    H = model_hits(d, x)
    for a in AREAS:
        cl = "sa70a_%s_hit" % a
        try:
            cc, _ = clump_coords(d, x, cl)
        except KeyError:
            continue
        for n, _p in cc:
            if n in (cl, "chara", "ground", "camera", "shadow"):
                assert any(is_identity(t) for t in C[n]), (cl, n, C[n])
    world = {"ground": [], "chara": [], "camera": []}
    for na, tris in H.items():
        parts = na.split("_")  # sa70a_area01_hit_ground
        area, kind = parts[1], parts[3]
        if kind not in world:
            continue
        ax, ay, az = anchor[area]
        for flags, v in tris:
            world[kind].append((flags, tuple(v[i] + (ax, ay, az)[i % 3] for i in range(9))))
    return anchor, world


def normal(v):
    e1 = [v[3] - v[0], v[4] - v[1], v[5] - v[2]]
    e2 = [v[6] - v[0], v[7] - v[1], v[8] - v[2]]
    n = [e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2], e1[0] * e2[1] - e1[1] * e2[0]]
    return n, math.sqrt(sum(c * c for c in n))


def ground_at(G, x, y, zmax):
    """Wie col_ground in nh_col.h (double): hoechster Boden <= zmax an (x, y)."""
    best = None
    for v in G:
        ax, ay, az, bx, by, bz, cx, cy, cz = v
        d = (by - cy) * (ax - cx) + (cx - bx) * (ay - cy)
        if abs(d) < 1e-3:
            continue
        l1 = ((by - cy) * (x - cx) + (cx - bx) * (y - cy)) / d
        l2 = ((cy - ay) * (x - cx) + (ax - cx) * (y - cy)) / d
        l3 = 1 - l1 - l2
        if l1 < -1e-4 or l2 < -1e-4 or l3 < -1e-4:
            continue
        z = l1 * az + l2 * bz + l3 * cz
        if z <= zmax and (best is None or z > best):
            best = z
    return best


def fmt(v):
    s = "%.9g" % v
    if "." not in s and "e" not in s:
        s += ".0"
    return s + "f"


def main():
    anchor, world = load()
    G = [v for f, v in world["ground"] if abs((v[3] - v[0]) * (v[7] - v[1]) - (v[4] - v[1]) * (v[6] - v[0])) / 2 > 1.0]
    W = []
    for f, v in world["chara"]:
        n, ln = normal(v)
        if ln > 1e-6 and abs(n[2]) / ln < 0.7:
            W.append(v)
    Cm = [v for f, v in world["camera"] if normal(v)[1] > 1e-6]
    print("Anker:", anchor)
    print("Boden %d (von %d), Waende %d (von %d), Kamera %d (von %d)" % (
        len(G), len(world["ground"]), len(W), len(world["chara"]), len(Cm), len(world["camera"])))
    allx = [v[i] for v in G for i in (0, 3, 6)]
    ally = [v[i] for v in G for i in (1, 4, 7)]
    print("Boden-Bereich x %.0f..%.0f  y %.0f..%.0f" % (min(allx), max(allx), min(ally), max(ally)))

    lines = ["/* GENERIERT von tools/gen_konoha_col.py - nicht von Hand aendern.",
             "   Storm 4 sa70a.xfbin (Konoha, SA70A Gebiete 01-05): Kollisionsdreiecke in Weltkoordinaten (cm, z oben).",
             "   Anker: " + ", ".join("%s=(%g, %g, %g)" % ((a,) + anchor[a]) for a in AREAS),
             "   nh_col_ground: begehbare Flaechen | nh_col_wall: steile Figuren-Kollision | nh_col_cam: Kamera-Kollision */",
             "#ifndef NH_KONOHA_COL_H", "#define NH_KONOHA_COL_H",
             "#define NH_COL_GROUND_N %d" % len(G), "#define NH_COL_WALL_N %d" % len(W), "#define NH_COL_CAM_N %d" % len(Cm)]
    for name, arr in (("nh_col_ground", G), ("nh_col_wall", W), ("nh_col_cam", Cm)):
        lines.append("static const float %s[%d][9] = {" % (name, len(arr)))
        for v in arr:
            lines.append("    {" + ", ".join(fmt(c) for c in v) + "},")
        lines.append("};")
    lines.append("#endif")
    with open(OUT_H, "w", newline="\n") as f:
        f.write("\n".join(lines) + "\n")
    print("geschrieben:", os.path.normpath(OUT_H))

    # Pruefpunkte fuer den C-Test: Hauptstrasse, Platz, Gebietsgrenzen, Zufall
    rnd = random.Random(1234)
    pts = [(0, 1000, 100), (0, 4000, 100), (0, 6000, 0), (0, 10000, -300), (0, 22800, -300), (0, 26000, 0),
           (0, 30000, 300), (0, 33000, 600), (0, 40000, 1100), (0, 43000, 1500), (0, 45000, 1900),
           (-200, 800, 50), (5000, 36000, 900), (0, -1500, 100), (0, 60000, 5000)]
    for _ in range(400):
        pts.append((rnd.uniform(-7000, 7000), rnd.uniform(-2000, 50000), rnd.uniform(-500, 2500)))
    rows = []
    for x, y, zmax in pts:
        g = ground_at(G, x, y, zmax)
        rows.append((x, y, zmax, 1 if g is not None else 0, g if g is not None else 0.0))
    t = ["/* GENERIERT von tools/gen_konoha_col.py: Pruefpunkte {x, y, zmax, gefunden, boden} (Python-Ergebnis) */",
         "static const float nh_col_test_pts[%d][5] = {" % len(rows)]
    for r in rows:
        t.append("    {" + ", ".join(fmt(float(c)) for c in r) + "},")
    t.append("};")
    with open(OUT_TEST, "w", newline="\n") as f:
        f.write("\n".join(t) + "\n")
    print("geschrieben:", os.path.normpath(OUT_TEST), len(rows), "Punkte, davon mit Boden:", sum(r[3] for r in rows))
    for r in rows[:15]:
        print("  Boden bei (%.0f, %.0f) <= %.0f: %s" % (r[0], r[1], r[2], ("%.1f" % r[4]) if r[3] else "keiner"))


if __name__ == "__main__":
    main()
