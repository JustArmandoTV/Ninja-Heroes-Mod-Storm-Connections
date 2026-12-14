"""Zeigt Objektgruppen (Pfade/Namen) einer Storm-4-Stage-Datei, optional gefiltert.

  python tools/stage_nodes.py sa70a area01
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
    needle = sys.argv[2] if len(sys.argv) > 2 else ""
    b = CpkBuilder(STAGE2)
    data = b.get("data/stage/%s.xfbin" % stage)
    b.close()
    chunks = parse(data)
    print("=== %s: %d Bytes, %d Chunks" % (stage, len(data), len(chunks)))
    by_path = collections.Counter(p for _t, p, _n, _b, _o in chunks)
    print("--- Pfade (%d) ---" % len(by_path))
    for p, c in sorted(by_path.items()):
        if not needle or needle.lower() in p.lower():
            print("  %-58s %d Chunks" % (p, c))
    names = sorted({n for _t, _p, n, _b, _o in chunks if n})
    print("--- Namen (%d) ---" % len(names))
    for n in names:
        if not needle or needle.lower() in n.lower():
            print("  ", n)


if __name__ == "__main__":
    main()
