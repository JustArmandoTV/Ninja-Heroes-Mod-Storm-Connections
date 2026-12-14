"""TESTVARIANTE (nur zum Pruefen der Grafik ohne DLL): "Geschichte" zeigt den Storm-4-Abenteuer-Hintergrund.

Nimmt die Dateien aus build/ und schreibt nach build_test/:
  - StageInfo: Namen STAGE_MODESEL_HIS <-> STAGE_MODESEL_ADV vertauscht (gleich lang, 17 Zeichen)
    -> die EXE laedt fuer "Geschichte" (Hash von STAGE_MODESEL_HIS) den Storm-4-Bereich
  - r01: Animationsnamen modesel_his01_* -> modesel_hisxx_*, modesel_adv00_*00 -> modesel_his01_*
    -> Kamera + Naruto spielen die Storm-4-Abenteuer-Animation
  - modesel_nsa.xfbin unveraendert aus build/
Nach dem Test wieder die normale Variante (build/) einspielen!
"""
import os
import shutil
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "tools"))
sys.path.insert(0, r"C:\Users\DEIN_NAME\Desktop\Naruto Storm Impact\tools")
from build_stage import STAGEINFO, R01, STAGE_FILE, stageinfo_payload, find_entry, q  # noqa: E402
from xfbin_dump import replace_binary  # noqa: E402
from xfbin_lib import Xfbin  # noqa: E402

SRC = os.path.join(HERE, "build")
OUT = os.path.join(HERE, "build_test")


def rd(rel):
    return open(os.path.join(SRC, rel), "rb").read()


def wr(rel, data):
    p = os.path.join(OUT, rel)
    os.makedirs(os.path.dirname(p), exist_ok=True)
    open(p, "wb").write(data)
    print(f"  -> {rel} ({len(data):,} Bytes)")


def main():
    # StageInfo: Namen tauschen
    si = rd(STAGEINFO)
    d = bytearray(stageinfo_payload(si))
    a, b = b"STAGE_MODESEL_HIS", b"STAGE_MODESEL_ADV"
    ea, eb = find_entry(d, a), find_entry(d, b)
    ta, tb = ea + q(d, ea), eb + q(d, eb)
    assert d[ta:ta + 18] == a + b"\0" and d[tb:tb + 18] == b + b"\0"
    d[ta:ta + 17], d[tb:tb + 17] = b, a
    wr(STAGEINFO, replace_binary(si, "stageInfo", bytes(d)))

    # r01: Animationsnamen tauschen
    x = Xfbin.parse(rd(R01))
    ren = {}
    for ph in ("ent", "in", "loop", "out"):
        ren[f"modesel_his01_{ph}"] = f"modesel_hisxx_{ph}"
        ren[f"modesel_adv00_{ph}00"] = f"modesel_his01_{ph}"
    for old in ren:
        assert x.names.count(old) == 1, old
    x.names = [ren.get(n, n) for n in x.names]
    assert len(set(x.names)) == len(x.names)
    wr(R01, x.serialize())

    os.makedirs(os.path.dirname(os.path.join(OUT, STAGE_FILE)), exist_ok=True)
    shutil.copyfile(os.path.join(SRC, STAGE_FILE), os.path.join(OUT, STAGE_FILE))
    print(f"  -> {STAGE_FILE} (Kopie)")


if __name__ == "__main__":
    main()
