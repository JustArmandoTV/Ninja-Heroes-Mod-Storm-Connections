"""Druckt die Zahlenfelder der Objekt-Datensaetze (0xB0) eines AdvStageInfo-Eintrags.

Die Textzeiger-Felder werden als Text gezeigt, alle anderen 8-Byte-Felder als u64/float.
  python tools/dump_recnum.py orig STAGE_SA70A_AREA01
  python tools/dump_recnum.py build STAGE_NH_KONOHA
  python tools/dump_recnum.py s4 STAGE_SA70A_AREA01
"""
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
PROJ = os.path.dirname(HERE)
sys.path.insert(0, PROJ)
sys.path.insert(0, os.path.join(PROJ, "tools"))
sys.path.insert(0, r"C:\Users\DEIN_NAME\Desktop\Naruto Storm Impact\tools")

from build_hub import (ADV_ENTRY, ADV_REC, ADV_REC_PTRS, _cs, _q, adv_decode,
                       bin_body, read_orig, Xfbin)  # noqa: E402
from cpk_build import CpkBuilder  # noqa: E402

REL = "data/stage/AdvStageInfo.bin.xfbin"
S4 = r"C:\Program Files (x86)\Steam\steamapps\common\NARUTO SHIPPUDEN Ultimate Ninja STORM 4\data"
NUM = [o for o in range(0, ADV_REC, 8) if o not in ADV_REC_PTRS]


def load(src):
    if src == "build":
        d = open(os.path.join(PROJ, "build", REL), "rb").read()
    elif src == "s4":
        b = CpkBuilder(os.path.join(S4, "launch", "data1.cpk"))
        d = b.get(REL)
        b.close()
    else:
        d = read_orig(REL)
    return bin_body(Xfbin.parse(d), d, "advStageInfo")[4:]


def main():
    src = sys.argv[1] if len(sys.argv) > 1 else "orig"
    names = sys.argv[2:] or ["STAGE_NH_KONOHA"]
    body = load(src)
    ents = {e["name"].decode(): e for e in adv_decode(body)}
    print("Quelle:", src, "| Eintraege:", len(ents))
    for nm in names:
        e = ents.get(nm)
        if e is None:
            print("== %s: FEHLT" % nm)
            continue
        # Rohdaten des Eintrags erneut holen (adv_decode verliert die Lage)
        ei = None
        for i in range(struct.unpack_from("<I", body, 4)[0]):
            p = 0x10 + i * ADV_ENTRY
            if _cs(body, p + _q(body, p)) == nm.encode():
                ei = p
                break
        rl = ei + 0x30 + _q(body, ei + 0x30)
        print("== %s: %d Dateien, %d Objekte  (Bereich '%s', Bild '%s')"
              % (nm, len(e["files"]), len(e["recs"]), e["area"].decode(errors="replace"),
                 e["img"].decode(errors="replace")))
        for r, (raw, strs) in enumerate(e["recs"]):
            rs = rl + r * ADV_REC
            vals = []
            for o in NUM:
                v = _q(body, rs + o)
                f = struct.unpack("<f", struct.pack("<q", v)[:4])[0]
                if v == 0:
                    continue
                if v < 0x1000000 and abs(f) > 1e-6 and abs(f) < 1e9:
                    vals.append("%02x=%d/%.3f" % (o, v, f))
                else:
                    vals.append("%02x=%d" % (o, v))
            print("  [%2d] %-32s %s" % (r, strs[0].decode(errors="replace"), " ".join(vals)))


if __name__ == "__main__":
    main()
