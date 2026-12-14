"""Druckt Weltpositionen von Stage-Objekten (Baum/Bauwerk) aus sa70a.xfbin (nur lesend).

Weltkoordinate = Anker des Gebiets (sa70a_dmy_areaNN) + lokale Coord-Position.
  python tools/stage_coords.py            # Uebersicht: Anzahl je Gebiet, y-Bereich
  python tools/stage_coords.py plant      # alle Treffer eines Musters mit Position
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, r"C:\Users\DEIN_NAME\Desktop\Naruto Storm Impact\tools")

import gen_konoha_col as g  # noqa: E402
from cpk_build import CpkBuilder  # noqa: E402
from xfbin_lib import Xfbin  # noqa: E402


def load_coords():
    b = CpkBuilder(os.path.join(g.S4, "sim", "stage2.cpk"))
    d = b.get("data/stage/sa70a.xfbin")
    b.close()
    x = Xfbin.parse(d)
    C = g.coords(d, x)
    anchor = {}
    for a in g.AREAS:
        p, r, sc = C["sa70a_dmy_" + a][0]
        anchor[a] = tuple(p)
    return C, anchor


def area_of(name):
    for a in g.AREAS:
        if a in name:
            return a
    return "area00"


def main():
    C, anchor = load_coords()
    pat = sys.argv[1] if len(sys.argv) > 1 else ""
    print("Anker:", ", ".join("%s=%s" % (a, tuple(round(v) for v in anchor[a])) for a in g.AREAS))
    hits = []
    for nm, lst in C.items():
        if pat and pat.lower() not in nm.lower():
            continue
        a = area_of(nm)
        ax, ay, az = anchor.get(a, (0.0, 0.0, 0.0))
        for (p, r, sc) in lst:
            hits.append((a, nm, (p[0] + ax, p[1] + ay, p[2] + az), r, sc))
    print("%d Coord-Eintraege%s" % (len(hits), (" fuer Muster '%s'" % pat) if pat else ""))
    by_area = {}
    for a, nm, w, r, sc in hits:
        by_area.setdefault(a, []).append(w)
    for a in sorted(by_area):
        ys = [w[1] for w in by_area[a]]
        print("  %-7s %4d Nodes, y %8.0f .. %8.0f" % (a, len(by_area[a]), min(ys), max(ys)))
    if pat:
        for a, nm, w, r, sc in sorted(hits, key=lambda h: h[0]):
            flag = "" if g.is_identity((r, r, sc)) else ""
            print("  %-7s %-38s x %8.1f y %8.1f z %8.1f  rot(%6.1f %6.1f %6.1f)%s"
                  % (a, nm, w[0], w[1], w[2], r[0], r[1], r[2], flag))


if __name__ == "__main__":
    main()
