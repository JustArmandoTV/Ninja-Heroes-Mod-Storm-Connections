"""Listet Clump-Knoten einer Stage (Name, Eltern, Seite) und findet Namen, die in mehreren Seiten vorkommen.

  python tools/clump_nodes.py sa70a            # alle Clumps, Dopplungen
  python tools/clump_nodes.py sa70a sa70a_area01_dmy01
"""
import collections
import os
import struct
import sys

PROJ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(PROJ, "tools"))
sys.path.insert(0, r"C:\Users\DEIN_NAME\Desktop\Naruto Storm Impact\tools")

from cpk_build import CpkBuilder  # noqa: E402
from xfbin_lib import Xfbin  # noqa: E402

S4 = r"C:\Program Files (x86)\Steam\steamapps\common\NARUTO SHIPPUDEN Ultimate Ninja STORM 4"


def main():
    stage = sys.argv[1] if len(sys.argv) > 1 else "sa70a"
    only = sys.argv[2:] if len(sys.argv) > 2 else []
    b = CpkBuilder(os.path.join(S4, "data", "sim", "stage2.cpk"))
    d = b.get("data/stage/%s.xfbin" % stage)
    b.close()
    x = Xfbin.parse(d)
    defs = collections.defaultdict(list)  # Name -> [(Seite, Clump, Eltern)]
    for k, pg in enumerate(x.pages):
        refs = x.page_refs(pg)
        path = next((pa for (t, pa, na) in refs if pa), "?")
        for (t, pa, na, pos, size) in pg["chunks"]:
            if t != "nuccChunkClump":
                continue
            body = d[pos + 12:pos + 12 + size]
            n = struct.unpack_from(">H", body, 4)[0]
            par = struct.unpack_from(">%dh" % n, body, 8)
            idx = struct.unpack_from(">%dI" % n, body, 8 + 2 * n)
            for j, ii in enumerate(idx):
                nm = refs[ii][2] if ii < len(refs) else "?REF%d" % ii
                defs[nm].append((path, na, par[j]))
            if not only or any(o.lower() in path.lower() or o.lower() == na.lower() for o in only):
                print("=== Seite %d %s | Clump %s: %d Knoten" % (k, path, na, n))
                for j, ii in enumerate(idx):
                    print("   %2d %-40s Eltern %d" % (j, refs[ii][2] if ii < len(refs) else "?", par[j]))
    print("=== Namen in mehreren Seiten/Clumps:")
    for nm, lst in sorted(defs.items()):
        if len({p for p, _c, _pa in lst}) > 1:
            print("  %-40s %d x: %s" % (nm, len(lst), ", ".join(sorted({p.split(chr(92))[-1] for p, _c, _pa in lst}))))


if __name__ == "__main__":
    main()
