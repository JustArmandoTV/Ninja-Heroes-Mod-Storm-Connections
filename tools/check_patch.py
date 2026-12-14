"""Vergleicht die Stage-Dateien im Patch-CPK des Spiels mit den Storm-4-Originalen (nur lesend).

  python tools/check_patch.py
"""
import hashlib
import os
import sys

PROJ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, PROJ)
sys.path.insert(0, os.path.join(PROJ, "tools"))
sys.path.insert(0, r"C:\Users\DEIN_NAME\Desktop\Naruto Storm Impact\tools")

from cpk_build import CpkBuilder  # noqa: E402
import build_hub  # noqa: E402

GAME = r"D:\SteamLibrary\steamapps\common\NARUTO X BORUTO Ultimate Ninja STORM CONNECTIONS"
PATCH = os.path.join(GAME, "data", "patch", "171", "common.cpk")
S4 = r"C:\Program Files (x86)\Steam\steamapps\common\NARUTO SHIPPUDEN Ultimate Ninja STORM 4"
STAGE2 = os.path.join(S4, "data", "sim", "stage2.cpk")


def main():
    mine = CpkBuilder(PATCH)
    src = CpkBuilder(STAGE2)
    for f in build_hub.S4_STAGE_FILES:
        a = mine.get(f)
        b = src.get(f)
        ok = a == b
        print("%-46s patch %10d %s | s4 %10d %s | %s" % (
            f, len(a or b""), hashlib.md5(a).hexdigest()[:10] if a else "-",
            len(b or b""), hashlib.md5(b).hexdigest()[:10] if b else "-",
            "GLEICH" if ok else "ABWEICHUNG"))
    mine.close()
    src.close()


if __name__ == "__main__":
    main()
