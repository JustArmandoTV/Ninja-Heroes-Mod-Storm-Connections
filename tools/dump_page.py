"""Listet die Chunks (Typ, Name, Groesse) der Seiten, die zu einem Objektnamen gehoeren.

  python tools/dump_page.py sa70a_area01_build01
  python tools/dump_page.py sa70a_area01_plant
"""
import collections
import os
import sys

PROJ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(PROJ, "tools"))
sys.path.insert(0, r"C:\Users\DEIN_NAME\Desktop\Naruto Storm Impact\tools")

from cpk_build import CpkBuilder  # noqa: E402
from xfbin_lib import Xfbin  # noqa: E402

S4 = r"C:\Program Files (x86)\Steam\steamapps\common\NARUTO SHIPPUDEN Ultimate Ninja STORM 4"
STAGE2 = os.path.join(S4, "data", "sim", "stage2.cpk")


def main():
    nd = sys.argv[1] if len(sys.argv) > 1 else "sa70a_area01_build01"
    b = CpkBuilder(STAGE2)
    d = b.get("data/stage/sa70a.xfbin")
    b.close()
    x = Xfbin.parse(d)
    for k, pg in enumerate(x.pages):
        refs = x.page_refs(pg)
        paths = [pa for (t, pa, na) in refs if pa]
        names = [na for (t, pa, na) in refs if na]
        if not any(nd.lower() in (p or "").lower() or nd.lower() in (n or "").lower() for p, n in zip(paths, names)):
            continue
        print("=== Seite %d: %s" % (k, paths[0] if paths else "?"))
        for (t, pa, na, pos, size) in pg["chunks"]:
            print("    %-26s %-52s %7d" % (t, na, size))
        print("    Chunk-Typen:", dict(collections.Counter(t for t, *_ in pg["chunks"])))


if __name__ == "__main__":
    main()
