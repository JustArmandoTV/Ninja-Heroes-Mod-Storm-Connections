"""Wandelt die Spielschrift aus Connections (DefineFont3 in data/ui/flash/OTHER/fonts_family/cmn/font.gfx,
"FOT-Matisse ProN EB") in eine TrueType-Datei launcher/assets/nh_font.ttf um, damit der Launcher damit zeichnen kann.

SWF-Glyphen: quadratische Kurven, EM = 1024 * 20 Einheiten, y nach unten -> TrueType: EM 1024, y nach oben,
Aussenkonturen im Uhrzeigersinn (Verschachtelungstiefe gerade), Loecher gegen den Uhrzeigersinn.
"""
import os
import struct
import sys

from fontTools.fontBuilder import FontBuilder
from fontTools.pens.ttGlyphPen import TTGlyphPen

sys.path.insert(0, r"C:\Users\DEIN_NAME\Desktop\NSUNS4 Engine\work")
from gfxinfo import header, tags  # noqa: E402

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = (r"D:\SteamLibrary\steamapps\common\NARUTO X BORUTO Ultimate Ninja STORM CONNECTIONS\data\ui\flash\OTHER"
       r"\fonts_family\cmn\font.gfx")
OUT = os.path.join(HERE, "assets", "nh_font.ttf")
SCALE = 20.0  # DefineFont3-Einheiten je TrueType-Einheit (EM 1024)


class Bits:
    def __init__(self, d, p):
        self.d, self.p, self.b = d, p, 0

    def u(self, n):
        v = 0
        for _ in range(n):
            byte = self.d[self.p]
            v = (v << 1) | ((byte >> (7 - self.b)) & 1)
            self.b += 1
            if self.b == 8:
                self.b, self.p = 0, self.p + 1
        return v

    def s(self, n):
        v = self.u(n)
        return v - (1 << n) if n and v & (1 << (n - 1)) else v

    def align(self):
        if self.b:
            self.b, self.p = 0, self.p + 1


def read_rect(d, p):
    b = Bits(d, p)
    n = b.u(5)
    v = [b.s(n) for _ in range(4)]
    b.align()
    return v, b.p


def shape_contours(d, p, end):
    """SHAPE -> Liste von Konturen; jede Kontur = Liste von Segmenten ('L', x, y) / ('Q', cx, cy, x, y)."""
    b = Bits(d, p)
    nfill, nline = b.u(4), b.u(4)
    x = y = 0
    contours, cur = [], None
    while b.p < end:
        if b.u(1) == 0:  # Nicht-Kante
            flags = b.u(5)
            if flags == 0:
                break
            if flags & 1:  # MoveTo
                n = b.u(5)
                x, y = b.s(n), b.s(n)
                cur = [("M", x, y)]
                contours.append(cur)
            if flags & 2:
                b.u(nfill)
            if flags & 4:
                b.u(nfill)
            if flags & 8:
                b.u(nline)
            if flags & 16:
                raise ValueError("neue Stile in Schriftzeichen")
        else:
            if cur is None:
                cur = [("M", x, y)]
                contours.append(cur)
            straight = b.u(1)
            n = b.u(4) + 2
            if straight:
                if b.u(1):
                    dx, dy = b.s(n), b.s(n)
                elif b.u(1):
                    dx, dy = 0, b.s(n)
                else:
                    dx, dy = b.s(n), 0
                x, y = x + dx, y + dy
                cur.append(("L", x, y))
            else:
                cdx, cdy, adx, ady = b.s(n), b.s(n), b.s(n), b.s(n)
                cx, cy = x + cdx, y + cdy
                x, y = cx + adx, cy + ady
                cur.append(("Q", cx, cy, x, y))
    return [c for c in contours if len(c) > 2]


def poly(c):
    pts = []
    for s in c:
        if s[0] == "Q":
            pts.append((s[1], s[2]))
        pts.append((s[-2], s[-1]))
    return pts


def area(pts):
    a = 0.0
    for i in range(len(pts)):
        x0, y0 = pts[i]
        x1, y1 = pts[(i + 1) % len(pts)]
        a += x0 * y1 - x1 * y0
    return a / 2


def inside(pt, pts):
    x, y = pt
    r = False
    j = len(pts) - 1
    for i in range(len(pts)):
        xi, yi = pts[i]
        xj, yj = pts[j]
        if (yi > y) != (yj > y) and x < (xj - xi) * (y - yi) / ((yj - yi) or 1e-9) + xi:
            r = not r
        j = i
    return r


def tt(v):
    return int(round(v / SCALE))


def build_glyph(contours):
    pen = TTGlyphPen(None)
    polys = [[(px, -py) for px, py in poly(c)] for c in contours]  # y nach oben
    for i, c in enumerate(contours):
        depth = sum(1 for j, q in enumerate(polys) if j != i and inside(polys[i][0], q))
        outer = depth % 2 == 0
        a = area(polys[i])  # >0 = gegen den Uhrzeigersinn (y oben)
        segs = [(s[0],) + tuple(v if k % 2 == 0 else -v for k, v in enumerate(s[1:])) for s in c]
        if (outer and a > 0) or (not outer and a < 0):  # umdrehen
            pts = [(segs[0][1], segs[0][2])]
            for s in segs[1:]:
                pts.append(s)
            rev = []
            end = (segs[-1][-2], segs[-1][-1])
            prev_end = [(segs[k][-2], segs[k][-1]) for k in range(len(segs))]
            rev.append(("M",) + end)
            for k in range(len(segs) - 1, 0, -1):
                s = segs[k]
                tgt = prev_end[k - 1]
                rev.append(("Q", s[1], s[2]) + tgt if s[0] == "Q" else ("L",) + tgt)
            segs = rev
        pen.moveTo((tt(segs[0][1]), tt(segs[0][2])))
        for s in segs[1:]:
            if s[0] == "L":
                pen.lineTo((tt(s[1]), tt(s[2])))
            else:
                pen.qCurveTo((tt(s[1]), tt(s[2])), (tt(s[3]), tt(s[4])))
        pen.closePath()
    return pen.glyph()


def main():
    d = open(SRC, "rb").read()
    d, p = header(d)
    for code, q, ln in tags(d, p, len(d)):
        if code == 75:
            break
    else:
        raise SystemExit("keine DefineFont3")
    fid, flags, lang, nl = struct.unpack_from("<HBBB", d, q)
    name = d[q + 5:q + 5 + nl].decode("utf-8", "replace")
    o = q + 5 + nl
    ng, = struct.unpack_from("<H", d, o)
    o += 2
    wide_off, wide_codes, layout = flags & 8, flags & 4, flags & 0x80
    fmt = "<I" if wide_off else "<H"
    sz = 4 if wide_off else 2
    base = o
    offs = [struct.unpack_from(fmt, d, o + i * sz)[0] for i in range(ng)]
    code_off = struct.unpack_from(fmt, d, o + ng * sz)[0]
    glyphs = []
    for i in range(ng):
        a = base + offs[i]
        e = base + (offs[i + 1] if i + 1 < ng else code_off)
        glyphs.append(shape_contours(d, a, e))
    co = base + code_off
    codes = [struct.unpack_from("<H" if wide_codes else "<B", d, co + i * (2 if wide_codes else 1))[0] for i in range(ng)]
    o = co + ng * (2 if wide_codes else 1)
    asc = desc = 0
    adv = [1024 * 20] * ng
    if layout:
        asc, desc, lead = struct.unpack_from("<hhh", d, o)
        o += 6
        adv = list(struct.unpack_from(f"<{ng}h", d, o))
    names = [".notdef"] + [f"g{i}" for i in range(ng)]
    gl = {".notdef": TTGlyphPen(None).glyph()}
    metrics = {".notdef": (512, 0)}
    cmap = {}
    for i in range(ng):
        g = build_glyph(glyphs[i])
        gl[f"g{i}"] = g
        metrics[f"g{i}"] = (max(0, tt(adv[i])), 0)
        cmap[codes[i]] = f"g{i}"
    fb = FontBuilder(1024, isTTF=True)
    fb.setupGlyphOrder(names)
    fb.setupCharacterMap(cmap)
    fb.setupGlyf(gl)
    for n in names:
        g = gl[n]
        g.recalcBounds(fb.font["glyf"])
        metrics[n] = (metrics[n][0], getattr(g, "xMin", 0) or 0)
    fb.setupHorizontalMetrics(metrics)
    a, ds = tt(asc) or 880, tt(desc) or 144
    fb.setupHorizontalHeader(ascent=a, descent=-ds)
    fb.setupNameTable({"familyName": "NH Storm", "styleName": "Regular", "fullName": "NH Storm Regular",
                       "psName": "NHStorm-Regular", "uniqueFontIdentifier": "NHStorm-Regular-1.0",
                       "version": "Version 1.000"}, mac=False)
    fb.setupOS2(sTypoAscender=a, sTypoDescender=-ds, sTypoLineGap=0, usWinAscent=a + 40, usWinDescent=ds + 40,
                usWeightClass=700, achVendID="NHST", fsType=0, ulUnicodeRange1=0x00000003,
                ulCodePageRange1=0x00000003, fsSelection=0x40, sxHeight=500, sCapHeight=700,
                usFirstCharIndex=min(cmap), usLastCharIndex=min(max(cmap), 0xFFFF))
    fb.setupPost()
    fb.save(OUT)
    print(f"ok: {name!r} {ng} Zeichen -> {OUT}; Ascent {a} Descent {ds}; Beispiel-Codes",
          "".join(chr(c) for c in sorted(cmap)[:120]))


if __name__ == "__main__":
    main()
