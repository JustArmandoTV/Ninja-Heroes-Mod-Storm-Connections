"""Vergleicht Chunk-Typen der Objektgruppen einer Stage-Datei (nur lesend).

  python tools/stage_chunks.py sa70a area01_plant
"""
import collections
import os
import sys

PROJ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(PROJ, "tools"))
sys.path.insert(0, r"C:\Users\DEIN_NAME\Desktop\Naruto Storm Impact\tools")

from cpk_build import CpkBuilder  # noqa: E402
from xfbin_dump import parse  # noqa: E402

S4 = r"C:\Program Files (x86)\Steam\steamapps\common\NARUTO SHIPPUDEN Ultimate Ninja STORM 4"
STAGE2 = os.path.join(S4, "data", "sim", "stage2.cpk")


def main():
    stage = sys.argv[1] if len(sys.argv) > 1 else "sa70a"
    needles = sys.argv[2:] or ["area01_plant"]
    b = CpkBuilder(STAGE2)
    data = b.get("data/stage/%s.xfbin" % stage)
    b.close()
    chunks = parse(data)
    for nd in needles:
        sel = [c for c in chunks if nd.lower() in c[1].lower() or nd.lower() in (c[2] or "").lower()]
        print("=== %s: %d Chunks" % (nd, len(sel)))
        by = collections.Counter()
        for t, p, n, body, _pos in sel:
            by[(p, t)] += 1
        for (p, t), c in sorted(by.items()):
            print("  %-58s %-24s %3d" % (p, t, c))
        names = [n for _t, _p, n, _b, _o in sel if n]
        for n in names[:40]:
            print("     ", n)
        if len(names) > 40:
            print("      ... %d weitere" % (len(names) - 40))


if __name__ == "__main__":
    main()
