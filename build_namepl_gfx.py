"""v58: Namensschild ueber dem Ninja-Battle-Herausforderer (Nutzerwunsch nach Test v56, Vorbild Storm Revolution).

Revolution zeichnete ueber Doppelgaengern ein Schild: dunkler Balken, links oben / rechts unten (um 180 gedreht) eine
blaue Wolke (dataRegion.cpk data/ui/adv/adv_free_r00.xfbin, Textur adv_free_clone_id_base00, 28 x 32), Spielername in
Weiss. Den Text schrieb Revolution selbst -> hier eine eigene kleine Einblendung mit der Connections-Spielschrift:

  OTHER/xcmn_subtitle/nh_namepl.gfx = Connections-xcmn_subtitle.gfx (Untertitel, Klasse nut_subtitle mit Namensfeld
  txt_name = xcmn_font smb_font) mit
   - neuen Bildern (DefineBitsLossless2): Wolke 28 x 32 und Balken = letzte Spalte der Wolken-Textur (1 x 32)
   - neuen Formen (DefineShape, Bitmap-Fuellung): Wolke 42 x 48 (x 1,5 fuer 1080p), Balken 1 x 48
   - Sprite 26 (nut_subtitle) neu: cap_l, bar, cap_r (Wolke um 180 gedreht), txt_name, txt_msg (unsichtbar, frame1
     setzt es), ohne line; 1 Bild (frame2..8 laufen nie)
   - all_nut (Sprite 27, Einblenden Alpha 0 -> 1, stoppt im Bild 1 bei Alpha 0 - die EXE spielt es sonst ab) neu:
     1 Bild, subtitle ohne Farbaenderung -> sofort sichtbar; Ein-/Ausblenden macht die DLL (Lage ausserhalb)
   - nut_subtitle behaelt 8 Bilder (Klasse meldet Bildskripte fuer 1..8 an), Inhalt nur im ersten
   - Wurzel ohne all_subepi (Unterepisoden-Banner)
   - ABC: SetName(String) = Groesse/Farbe weiss/Mitte (CCD_PIVOT_CC)/SetText;
          Set3Line(x, y, half, scale) = Schild an Bildschirmstelle (x, y), v67 Groesse scale, Balken 2*half breit, Wolken aussen,
          Rueckgabe true (v59; v58: GetTextFieldWidth)
  Alles Uebrige (Schriftimport ../xcmn/xcmn_font.swf, Klassen) bleibt Byte fuer Byte.
Die DLL laedt "data/ui/flash/FLASH_PLAT/xcmn_subtitle/nh_namepl.swf" und ruft _root.all_nut.subtitle.SetName/Set3Line.
"""
import os
import struct
import sys
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [os.path.join(HERE, "tools"), r"C:\Users\DEIN_NAME\Desktop\NSUNS4 Engine\work",
                r"C:\Users\DEIN_NAME\Desktop\Naruto Storm Impact\tools"]
from gfxinfo import header, tags  # noqa: E402
from avm2abc import ABC, W, OPS, R  # noqa: E402
import avm2_stackcheck  # noqa: E402

CONN = r"D:\SteamLibrary\steamapps\common\NARUTO X BORUTO Ultimate Ninja STORM CONNECTIONS\data\ui\flash\OTHER"
SRC = os.path.join(CONN, "xcmn_subtitle", "xcmn_subtitle.gfx")
OUT = os.path.join(HERE, "build", "ui", "flash", "OTHER", "xcmn_subtitle", "nh_namepl.gfx")
REV = r"C:\Program Files (x86)\Steam\steamapps\common\NARUTO SHIPPUDEN ULTIMATE NINJA STORM REVOLUTION\data\sim"
REV_FILE = "data/ui/adv/adv_free_r00.xfbin"
REV_TEX = "adv_free_clone_id_base00"

SCALE = 1.5             # Revolution 720p -> Connections-Buehne 1920 x 1080
CAP_W, CAP_H = 42, 48   # 28 x 32 * 1.5
NAME_SIZE = 30          # Schriftgroesse (Untertitel 32)
TXT_Y = 2               # v63 (Test v62: bei 8 ~6 px zu tief, v61: bei -8 zu hoch)
ID_BMP_CAP, ID_BMP_BAR, ID_SHP_CAP, ID_SHP_BAR = 28, 29, 30, 31
SPRITE_NUT = 27         # all_nut
SPRITE_SUB = 26         # nut_subtitle
CH_TXT = 25             # nut_xcmn_font_4 (enthaelt 'txt' = smb_font)


# ---------------- Bild aus Revolution ----------------
def rev_texture():
    from rev_cpk import extract_bytes
    from xfbin_dump import parse
    from nut2png import nut_textures, to_image
    d = extract_bytes(os.path.join(REV, "dataRegion.cpk"), [REV_FILE])[REV_FILE]
    for t, path, name, body, _pos in parse(d):
        if t == "nuccChunkTexture" and name == REV_TEX:
            fmt, w, h, data, _off = next(nut_textures(body))
            img = to_image(fmt, w, h, data).convert("RGBA")
            assert img.size == (28, 32), img.size
            return img
    raise KeyError(REV_TEX)


def lossless2(cid, img):
    """DefineBitsLossless2, Format 5 (ARGB, vormultipliziert)"""
    w, h = img.size
    raw = bytearray()
    for y in range(h):
        for x in range(w):
            r, g, b, a = img.getpixel((x, y))
            raw += bytes((a, r * a // 255, g * a // 255, b * a // 255))
    return tag(36, struct.pack("<HBHH", cid, 5, w, h) + zlib.compress(bytes(raw), 9))


# ---------------- SWF-Bausteine ----------------
class Bits:
    def __init__(self):
        self.bits = []

    def ub(self, n, v):
        assert 0 <= v < (1 << n), (n, v)
        self.bits += [(v >> (n - 1 - i)) & 1 for i in range(n)]

    def sb(self, n, v):
        assert -(1 << (n - 1)) <= v < (1 << (n - 1)), (n, v)
        self.ub(n, v & ((1 << n) - 1))

    def bytes(self):
        b = self.bits + [0] * (-len(self.bits) % 8)
        return bytes(int("".join(map(str, b[i:i + 8])), 2) for i in range(0, len(b), 8))


def nb(*vals):
    return max(1, max((v.bit_length() if v >= 0 else (~v).bit_length()) + 1 for v in vals))


def tag(code, body):
    if len(body) < 63:
        return struct.pack("<H", (code << 6) | len(body)) + body
    return struct.pack("<HI", (code << 6) | 0x3f, len(body)) + body


def rect(x0, x1, y0, y1):
    b = Bits()
    n = nb(x0, x1, y0, y1)
    b.ub(5, n)
    for v in (x0, x1, y0, y1):
        b.sb(n, v)
    return b.bytes()


def matrix(sx=1.0, sy=1.0, tx=0, ty=0):
    """tx/ty in Twips"""
    b = Bits()
    if (sx, sy) != (1.0, 1.0):
        a, c = int(round(sx * 65536)), int(round(sy * 65536))
        b.ub(1, 1); n = nb(a, c); b.ub(5, n); b.sb(n, a); b.sb(n, c)
    else:
        b.ub(1, 0)
    b.ub(1, 0)
    n = nb(tx, ty) if (tx or ty) else 0
    b.ub(5, n)
    if n:
        b.sb(n, tx); b.sb(n, ty)
    return b.bytes()


def bitmap_rect_shape(sid, bmp, w_px, h_px, fill_sx, fill_sy):
    W_, H_ = w_px * 20, h_px * 20
    body = struct.pack("<H", sid) + rect(0, W_, 0, H_)
    body += bytes([1, 0x41]) + struct.pack("<H", bmp) + matrix(fill_sx * 20, fill_sy * 20)  # 1 Fuellung, geclippt
    body += bytes([0])                                                                   # keine Linien
    b = Bits()
    b.ub(4, 1); b.ub(4, 0)                    # NumFillBits 1, NumLineBits 0
    b.ub(1, 0); b.ub(1, 0); b.ub(1, 0); b.ub(1, 1); b.ub(1, 0); b.ub(1, 1)  # Stil: FillStyle1 + MoveTo
    b.ub(5, 1); b.sb(1, 0); b.sb(1, 0)        # MoveTo (0, 0)
    b.ub(1, 1)                                 # FillStyle1 = 1 (rechts der Kante = innen, im Uhrzeigersinn)
    for horiz, d in ((1, W_), (0, H_), (1, -W_), (0, -H_)):
        n = nb(d)
        b.ub(1, 1); b.ub(1, 1); b.ub(4, max(0, n - 2)); b.ub(1, 0); b.ub(1, 0 if horiz else 1)
        b.sb(max(2, n), d)
    b.ub(1, 0); b.ub(5, 0)                     # Ende
    return tag(2, body + b.bytes())


def place2(depth, cid, name, mtx):
    return tag(26, bytes([0x26]) + struct.pack("<HH", depth, cid) + mtx + name.encode() + b"\0")


# ---------------- ABC ----------------
def raw_ops(code):
    r = R(code); out = []
    while r.p < len(code):
        pos = r.p; op = r.u8(); name, kinds = OPS[op]; args = []
        for k in kinds.split():
            if k == "u8": args.append(r.u8())
            elif k == "s24": args.append(r.s24())
            else: args.append(r.u30())
        out.append((pos, name, args))
    return out


class Asm:
    def __init__(self):
        self.w = W()

    def op(self, name, *u30):
        code = [c for c, (n, _k) in OPS.items() if n == name][0]
        self.w.u8(code)
        for v in u30: self.w.u30(v)
        return self

    def pushbyte(self, v): self.w.u8(0x24); self.w.u8(v & 0xff); return self
    def pushshort(self, v): self.w.u8(0x25); self.w.u30(v & 0xFFFFFFFF); return self

    def bytes(self): return bytes(self.w.b)


def patch_abc(a):
    def find_method(cls_name, meth):
        for inst in a.instances:
            if a.mn(inst["name"]).endswith(cls_name):
                for t in inst["traits"]:
                    if a.mn(t["name"]).split("::")[-1] == meth and t["kind"] & 0x0f == 1:
                        return t["data"]["method"]
        raise KeyError(cls_name + "." + meth)

    m_setname, m_set3, m_frame1 = (find_method("nut_subtitle", n) for n in ("SetName", "Set3Line", "frame1"))
    # Mehrfachnamen-Indizes aus dem Originalcode (genau wie der Compiler sie benutzt)
    idx = {}
    for m in (m_frame1, m_setname):
        for _p, n, args in raw_ops(a.body_of(m)["code"]):
            if n in ("getproperty", "setproperty", "getlex", "callproperty", "callpropvoid", "findpropstrict"):
                idx.setdefault(a.mn(args[0]).split("::")[-1], args[0])
    need = ["txt_name", "txt", "SetTextSize", "SetTextColor", "SetTextPivot", "smb_font", "CCD_COLOR_WHITE", "SetText",
            "getChildByName"]
    for k in need:
        assert k in idx, (k, sorted(idx))
    pivot_ref = idx["CCD_COLOR_WHITE"]

    def same_kind_name(ref, name):  # Mehrfachname gleicher Art/Namensraum wie ref, nur anderer Name
        k, d = a.mns[ref]
        assert k in (0x07, 0x09), hex(k)
        for i in range(1, len(a.mns)):
            k2, d2 = a.mns[i]
            if k2 == k and (d2[1] == d[1] if k == 0x09 else d2[0] == d[0]):
                if a.s(d2[0] if k == 0x09 else d2[1]) == name:
                    return i
        si = a.string_index(name)
        a.mns.append((k, (si, d[1]) if k == 0x09 else (d[0], si)))
        return len(a.mns) - 1

    idx["CCD_PIVOT_CC"] = same_kind_name(pivot_ref, "CCD_PIVOT_CC")
    gc = idx["getChildByName"]
    for n in ("x", "y", "scaleX", "scaleY", "GetTextFieldWidth"):
        idx[n] = same_kind_name(gc, n)

    # SetName(s): Groesse, weiss, Mitte, Text
    s = Asm()
    s.op("getlocal_0").op("pushscope")
    s.op("getlocal_0").op("getproperty", idx["txt_name"]).op("getproperty", idx["txt"]).op("coerce_a").op("setlocal_2")
    s.op("getlocal_2").pushbyte(NAME_SIZE).op("callpropvoid", idx["SetTextSize"], 1)
    s.op("getlocal_2").op("getlex", idx["smb_font"]).op("getproperty", idx["CCD_COLOR_WHITE"]).op("callpropvoid", idx["SetTextColor"], 1)
    s.op("getlocal_2").op("getlex", idx["smb_font"]).op("getproperty", idx["CCD_PIVOT_CC"]).op("callpropvoid", idx["SetTextPivot"], 1)
    s.op("getlocal_2").op("getlocal_1").op("callpropvoid", idx["SetText"], 1)
    s.op("returnvoid")
    b = a.body_of(m_setname)
    b["code"], b["max_stack"], b["locals"], b["exc"] = s.bytes(), 3, max(b["locals"], 3), []

    # Set3Line(x, y, half, scale): Lage + Breite + v67 Groesse (kleiner mit der Entfernung); Rueckgabe true
    s = Asm()
    s.op("getlocal_0").op("pushscope")
    s.op("getlocal_0").op("getlocal", 4).op("setproperty", idx["scaleX"])
    s.op("getlocal_0").op("getlocal", 4).op("setproperty", idx["scaleY"])
    s.op("getlocal_0").op("getlocal_1").op("setproperty", idx["x"])
    s.op("getlocal_0").op("getlocal_2").op("setproperty", idx["y"])
    s.op("getlocal_0").op("pushstring", a.string_index("cap_l")).op("callproperty", gc, 1)
    s.op("getlocal_3").op("negate").pushshort(CAP_W).op("subtract").op("setproperty", idx["x"])
    s.op("getlocal_0").op("pushstring", a.string_index("bar")).op("callproperty", gc, 1).op("dup")
    s.op("getlocal_3").op("negate").op("setproperty", idx["x"])
    s.op("getlocal_3").pushbyte(2).op("multiply").op("setproperty", idx["scaleX"])
    s.op("getlocal_0").op("pushstring", a.string_index("cap_r")).op("callproperty", gc, 1)
    s.op("getlocal_3").pushshort(CAP_W).op("add").op("setproperty", idx["x"])
    s.op("pushtrue").op("returnvalue")  # v59: true = angekommen (v58 gab GetTextFieldWidth zurueck -> kam nie an)
    b = a.body_of(m_set3)
    b["code"], b["max_stack"], b["locals"], b["exc"] = s.bytes(), 4, max(b["locals"], 5), []
    mi = a.methods[m_set3]
    mi["params"] = [0, 0, 0, 0]; mi["ret"] = 0; mi["flags"] &= ~0x88; mi["opts"] = None; mi["pnames"] = None

    for m in (m_setname, m_set3):
        b = a.body_of(m)
        err = avm2_stackcheck.check(b["code"], b["max_stack"], label="method#%d" % m)
        assert not err, err
    return m_setname, m_set3


# ---------------- Zusammenbau ----------------
def build():
    orig = open(SRC, "rb").read()
    assert orig[:3] == b"GFX"
    d, p = header(orig)
    img = rev_texture()
    bar = img.crop((27, 0, 28, 32))
    new_defs = (lossless2(ID_BMP_CAP, img) + lossless2(ID_BMP_BAR, bar) +
                bitmap_rect_shape(ID_SHP_CAP, ID_BMP_CAP, CAP_W, CAP_H, SCALE, SCALE) +
                bitmap_rect_shape(ID_SHP_BAR, ID_BMP_BAR, 1, CAP_H, 1.0, SCALE))
    hy = CAP_H * 10  # halbe Hoehe in Twips
    sprite = struct.pack("<HH", SPRITE_SUB, 8)
    sprite += place2(1, ID_SHP_CAP, "cap_l", matrix(tx=-(200 + CAP_W) * 20, ty=-hy))
    sprite += place2(2, ID_SHP_BAR, "bar", matrix(sx=400.0, tx=-200 * 20, ty=-hy))
    sprite += place2(3, ID_SHP_CAP, "cap_r", matrix(sx=-1.0, sy=-1.0, tx=(200 + CAP_W) * 20, ty=hy))
    sprite += place2(5, CH_TXT, "txt_name", matrix(tx=0, ty=TXT_Y * 20))
    sprite += place2(7, CH_TXT, "txt_msg", matrix(sx=0.0001, sy=0.0001, tx=-4000 * 20, ty=0))
    sprite += tag(1, b"") * 8 + tag(0, b"")
    nut = struct.pack("<HH", SPRITE_NUT, 1) + place2(1, SPRITE_SUB, "subtitle", matrix()) + tag(1, b"") + tag(0, b"")
    out = bytearray(orig[:p])
    top_places = 0
    stats = dict(abc=0, sprite=0, subepi=0, nut=0)
    for code, q, ln in tags(d, p, len(d)):
        # Kopf: kurz (2 Byte) oder lang (6 Byte)
        hdr_short = struct.unpack_from("<H", d, q - 2)[0]
        if (hdr_short >> 6) == code and (hdr_short & 0x3f) == ln:
            raw = d[q - 2:q + ln]
        else:
            raw = d[q - 6:q + ln]
        if code == 39 and struct.unpack_from("<H", d, q)[0] == SPRITE_NUT:
            out += tag(39, nut)
            stats["nut"] += 1
            continue
        if code == 39 and struct.unpack_from("<H", d, q)[0] == SPRITE_SUB:
            out += new_defs + tag(39, sprite)
            stats["sprite"] += 1
            continue
        if code == 26:
            top_places += 1
            if b"all_subepi\0" in d[q:q + ln]:
                stats["subepi"] += 1
                continue
        if code == 82:
            payload = d[q:q + ln]
            e = payload.index(b"\0", 4)
            a = ABC.parse(payload[e + 1:])
            assert a.serialize() == payload[e + 1:]
            ms = patch_abc(a)
            stats["abc"] += 1
            out += tag(82, payload[:e + 1] + a.serialize())
            continue
        out += raw
        if code == 0:
            break
    assert stats == dict(abc=1, sprite=1, subepi=1, nut=1), stats
    struct.pack_into("<I", out, 4, len(out))
    os.makedirs(os.path.dirname(OUT), exist_ok=True)
    open(OUT, "wb").write(out)
    open(OUT.replace("nh_namepl.gfx", "nh_namepl2.gfx"), "wb").write(out)  # v66: Kopie fuer den 2. Herausforderer
    open(OUT.replace("nh_namepl.gfx", "nh_namepl3.gfx"), "wb").write(out)  # v83: Kopie fuer "Suche Gegner" ueber dem Spieler
    for k in range(16):  # v88: Online-Hub - je naechstem Online-Spieler ein Schild (dll/nh_online.h OP_NAMES)
        open(OUT.replace("nh_namepl.gfx", "nh_nameop%02d.gfx" % k), "wb").write(out)
    # Gegenprobe: neu einlesen, Platzierungen/Klassen
    d2, p2 = header(bytes(out))
    codes = [c for c, _q, _l in tags(d2, p2, len(d2))]
    print("ok", OUT, len(orig), "->", len(out), "Tags", len(codes), "SetName/Set3Line = method#%d/#%d" % ms)


if __name__ == "__main__":
    build()
