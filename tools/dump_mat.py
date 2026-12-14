"""Hexdump der nuccChunkMaterial einer Stage-Seite (nur lesend).

  python tools/dump_mat.py sa70a sa70a_area01_build01
  python tools/dump_mat.py sa70a sa70a_area01_plant
  python tools/dump_mat.py sa82a sa82a_area01   (Connections-nativ, zum Vergleich)
"""
import os
import struct
import sys

PROJ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(PROJ, "tools"))
sys.path.insert(0, r"C:\Users\DEIN_NAME\Desktop\Naruto Storm Impact\tools")

from cpk_build import CpkBuilder  # noqa: E402
from xfbin_lib import Xfbin  # noqa: E402

S4 = r"C:\Program Files (x86)\Steam\steamapps\common\NARUTO SHIPPUDEN Ultimate Ninja STORM 4"
D = r"D:\SteamLibrary\steamapps\common\NARUTO X BORUTO Ultimate Ninja STORM CONNECTIONS\data"


def stage_bytes(stage):
    if os.path.exists(os.path.join(D, "sim", "stage2.cpk")):
        b = CpkBuilder(os.path.join(D, "sim", "stage2.cpk"))
        try:
            return b.get("data/stage/%s.xfbin" % stage)
        except KeyError:
            pass
        finally:
            b.close()
    b = CpkBuilder(os.path.join(S4, "data", "sim", "stage2.cpk"))
    d = b.get("data/stage/%s.xfbin" % stage)
    b.close()
    return d


def main():
    stage = sys.argv[1]
    needles = sys.argv[2:] or ["sa70a_area01_build01"]
    d = stage_bytes(stage)
    x = Xfbin.parse(d)
    for k, pg in enumerate(x.pages):
        refs = x.page_refs(pg)
        path = next((pa for (t, pa, na) in refs if pa), "?")
        if not any(nd.lower() in path.lower() for nd in needles):
            continue
        print("=== Seite %d: %s" % (k, path))
        for (t, pa, na, pos, size) in pg["chunks"]:
            if t != "nuccChunkMaterial":
                continue
            body = d[pos + 12:pos + 12 + size]
            u = struct.unpack("<%dI" % (len(body) // 4), body)
            print("  %-34s %3dB  %s" % (na, size, " ".join("%08x" % v for v in u)))


if __name__ == "__main__":
    main()
