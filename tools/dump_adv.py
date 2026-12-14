"""Gibt Datei- und Objektlisten von AdvStageInfo-Eintraegen aus (nur lesend).

  python tools/dump_adv.py                 # Original (data1.cpk.orig)
  python tools/dump_adv.py build           # gebaute Datei (build/...)
  python tools/dump_adv.py orig STAGE_SA70A_AREA01 ...
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
PROJ = os.path.dirname(HERE)
sys.path.insert(0, PROJ)
sys.path.insert(0, os.path.join(PROJ, "tools"))
sys.path.insert(0, r"C:\Users\DEIN_NAME\Desktop\Naruto Storm Impact\tools")

from build_hub import adv_decode, bin_body, read_orig, Xfbin  # noqa: E402

REL = "data/stage/AdvStageInfo.bin.xfbin"
DEFAULT = ["STAGE_SA70A_AREA01", "STAGE_SA70A_AREA02", "STAGE_SA70A_AREA03",
           "STAGE_SA70A_AREA04", "STAGE_SA70A_AREA05", "STAGE_SA70Z_SKY01",
           "STAGE_NH_KONOHA"]
REC_FIELDS = (0x00, 0x08, 0x10, 0x18, 0x38, 0x40, 0x50, 0x60, 0x78, 0x88, 0x90, 0xA0)


def main():
    src = sys.argv[1] if len(sys.argv) > 1 else "orig"
    names = sys.argv[2:] or DEFAULT
    if src == "build":
        path = os.path.join(PROJ, "build", REL)
        d = open(path, "rb").read()
    else:
        d = read_orig(REL)
    body = bin_body(Xfbin.parse(d), d, "advStageInfo")[4:]
    ents = {e["name"].decode(): e for e in adv_decode(body)}
    for nm in names:
        e = ents.get(nm)
        if e is None:
            print("== %s: FEHLT" % nm)
            continue
        print("== %s: %d Dateien, %d Objekte" % (nm, len(e["files"]), len(e["recs"])))
        print("   Dateien: %s" % ", ".join(f.decode() for f in e["files"]))
        for raw, strs in e["recs"]:
            txt = [s.decode() for s in strs]
            print("   - %-34s | %-28s | %s" % (txt[0], txt[1], txt[2]))


if __name__ == "__main__":
    main()
