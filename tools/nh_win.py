"""v82: Siegerpose im Hub (Nutzer: Dreieck -> Kampf-Siegerpose der Figur).

Connections hat die Sieges-Animationen <code>win10 (Pose, ohne Schleife) + win11 (Halten, Schleife) und win20/win21
in data/spc/<code>bod1c.xfbin (launch/data1.cpk) - die Datei laedt das Hub-Skript ohnehin (build_hub.load_script).
Schreibt dll/nh_win_gen.h: je Figur der Ninja-Battle-Liste (gleiche Codes wie nb_pool) die Laenge von win10/win20
in Bildern (30 je s, Anm-Kopf: Bildzahl/Bildgroesse) bzw. 0, wenn die Animation fehlt.
"""
import os
import re
import struct
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
TOOLS = r"C:\Users\DEIN_NAME\Desktop\Naruto Storm Impact\tools"
sys.path.insert(0, TOOLS)
from xfbin_dump import parse  # noqa: E402

GAME = r"D:\SteamLibrary\steamapps\common\NARUTO X BORUTO Ultimate Ninja STORM CONNECTIONS"
OUT = os.path.join(HERE, "..", "build", "win")
HDR = os.path.join(HERE, "..", "dll", "nh_win_gen.h")


def codes():
    t = open(os.path.join(HERE, "..", "dll", "nh_nb_pool_gen.h"), encoding="utf-8").read()
    return re.findall(r'\{\d+, "(\w{4})"', t)


def main():
    cs = codes()
    need = [c for c in cs if not os.path.exists(os.path.join(OUT, "data", "spc", f"{c}bod1c.xfbin"))]
    if need:
        subprocess.run([sys.executable, os.path.join(TOOLS, "cpk_extract.py"), os.path.join(GAME, "data", "launch", "data1.cpk"),
                        OUT] + [f"data/spc/{c}bod1c.xfbin" for c in need], check=True, cwd=TOOLS, stdout=subprocess.DEVNULL)
    rows = []
    for c in cs:
        p = os.path.join(OUT, "data", "spc", f"{c}bod1c.xfbin")
        lens = {}
        if os.path.exists(p):
            for t, _p, n, b, _o in parse(open(p, "rb").read()):
                if t == "nuccChunkAnm" and n in (f"{c}win10", f"{c}win11", f"{c}win20", f"{c}win21"):
                    fc, fs, _ne, lp = struct.unpack(">IIHH", b[:12])
                    lens[n[4:]] = (round(fc / fs), lp)
        w1 = lens["win10"][0] if "win10" in lens and "win11" in lens else 0
        w2 = lens["win20"][0] if "win20" in lens and "win21" in lens else 0
        rows.append((c, w1, w2))
    with open(HDR, "w", encoding="utf-8", newline="\n") as f:
        f.write("/* v82: Siegerpose im Hub - erzeugt von tools/nh_win.py, nicht von Hand */\n")
        f.write("/* je Figur: Laenge win10 / win20 in Bildern (30/s), 0 = fehlt (dann win1x bzw. keine Pose) */\n")
        f.write(f"#define NH_WIN_N {len(rows)}\n")
        f.write("static const struct { const char *code; int w1, w2; } nh_win[NH_WIN_N] = {\n")
        for c, a, b in rows:
            f.write(f'    {{"{c}", {a}, {b}}},\n')
        f.write("};\n")
    miss = [c for c, a, b in rows if not a and not b]
    print(f"nh_win_gen.h: {len(rows)} Figuren, ohne Siegerpose: {miss}")


if __name__ == "__main__":
    main()
