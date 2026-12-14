"""Setzt das fertige Logo (logo/out/tex_final.png) in modesel_txt_I4.xfbin aller Sprachen ein.

I4 = Frame "ult_adv" in modesel_txt.gfx, das "Ninja Heroes" anzeigt (vorher ungenutztes Storm-4-"Abenteuer").
Original-Kopf (xfbin + DDS) bleibt, nur die DXT5-Bilddaten werden ersetzt.
Ausgabe: build/data/ui/flash/OTHER/modesel/<sprache>/modesel_txt_I4.xfbin
"""
import io
import os
import struct
import sys

from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, r"C:\Users\DEIN_NAME\Desktop\Naruto Storm Impact\tools")
from cpk_build import CpkBuilder  # noqa: E402

CPK = r"D:\SteamLibrary\steamapps\common\NARUTO X BORUTO Ultimate Ninja STORM CONNECTIONS\data\launch\dataRegion.cpk"
LANGS = ["arae", "chi", "eng", "esmx", "fre", "ger", "idid", "ita", "kokr", "pol", "por", "rus", "spa", "thth", "zhcn"]
REL = "data/ui/flash/OTHER/modesel/{}/modesel_txt_I4.xfbin"
TEX = os.path.join(HERE, "logo", "out", "tex_final.png")


def dxt5_body(img, w, h):
    """Eigener genauerer BC3-Kompressor (tools/bc3.py) statt Pillow (Pillow: deutlich mehr Treppenkanten)."""
    sys.path.insert(0, os.path.join(HERE, "tools"))
    import bc3
    body = bc3.compress(img)
    assert len(body) == w * h
    return body


def main():
    src = CPK + ".orig" if os.path.exists(CPK + ".orig") else CPK
    cpk = CpkBuilder(src)
    tex = Image.open(TEX).convert("RGBA")
    body = None
    for lang in LANGS:
        rel = REL.format(lang)
        d = bytearray(cpk.get(rel))
        i = d.find(b"DDS ")
        h, w = struct.unpack_from("<II", d, i + 12)
        assert d[i + 84:i + 88] == b"DXT5" and (w, h) == tex.size, (lang, w, h)
        if body is None:
            body = dxt5_body(tex, w, h)
        d[i + 128:i + 128 + w * h] = body
        out = os.path.join(HERE, "build", rel)
        os.makedirs(os.path.dirname(out), exist_ok=True)
        open(out, "wb").write(d)
    cpk.close()
    # Gegenprobe: deutsche Datei dekodieren
    d = open(os.path.join(HERE, "build", REL.format("ger")), "rb").read()
    j = d.find(b"DDS ")
    chk = Image.open(io.BytesIO(d[j:j + 128 + 2048 * 1024])).convert("RGBA")
    chk.save(os.path.join(HERE, "logo", "out", "check_ger.png"))
    print("ok:", len(LANGS), "Sprachen")


if __name__ == "__main__":
    main()
