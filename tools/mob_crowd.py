"""Storm-4-NPCs (Konoha sa70a) als native Connections-Anm-Objekte.

Quelle (Storm 4, data/rpg/WIN64/advCommonParam.xfbin):
  mobPlacementParam  Gruppen sa70a_area01..05: Aussehen, Animation, Ort xyz (Welt, z oben), Drehung (Grad)
  mobLooksParam      Aussehen -> Modelldatei, Koerper-Clump, Farbe 0-2, Haar (Datei, Clump, Farbe, Kopfknochen),
                     Animationsdatei x{men,wma,boy,old,syn}bod1r.xfbin (Skelett rcmn00 Erwachsene / rcmn01 Kinder)
Connections spielt Menschenmengen als Anm-Objekte (data/sta/sta_mob/sta_mob_<gebiet>.xfbin, Skript
ccCreateAnmObjectWithPosRotScale), Modelle aus data/sta/sta_mob/sta_mob_mdl.xfbin (sta_<fam>_0<Farbe+1>bod1,
sta_<fam>hair_<x>0<Farbe+1>). Familien ohne Connections-Modell kommen als Storm-4-Datei data/rpg/<fam>bod1.xfbin dazu.

Je NPC eine Anm (Koerper + Haar), Platzierung ueber die Skript-Argumente (Ort, Drehung um z):
  Koerperknochen  = Storm-4-Kurven unveraendert (Storm 4 bindet rcmn00 -> Modell ebenfalls nur ueber den Namen)
  Zusatzknochen   = Ruhelage aus dem Clump (head01, spine_01, ...)
  Haar            = nativ gebacken: Wurzel = Welt des Kopfknochens je Bild, Modellknoten = Umkehrung (wie sta_mob)
Konventionen (am nativen sta_sa82a_area01_m00 nachgerechnet, Haarwurzel = FK(head01) auf 0,1 cm genau):
  gespeicherte Quaternion q (xyzw) -> FK benutzt konj(q); Format 8 (Euler, Grad) -> q = Rz(-z) Ry(-y) Rx(-x)
  Storm-4-Steh-Animationen schauen bei Drehung 0 nach -Y; Platzierung: Blick = Drehung - 90 Grad.
"""
import math
import os
import struct

from xfbin_lib import Xfbin
import kid_motion as km

S4 = r"C:\Program Files (x86)\Steam\steamapps\common\NARUTO SHIPPUDEN Ultimate Ninja STORM 4\data"
CO_MDL = "data/sta/sta_mob/sta_mob_mdl.xfbin"
OUT_FILE = "data/rpg/nh_mob_konoha.xfbin"
AREAS = ["sa70a_area01", "sa70a_area02", "sa70a_area03", "sa70a_area04", "sa70a_area05"]
KEEP_EVERY = 2  # v48 (Test v47 "viel zu viele NPCs", Entscheidung ~100): je Gebiet jede 2. Platzierung (136 -> ~70)
# v48 (Test v47 "manche NPCs haben komisch lange Haelse"): die Storm-4-Animation traegt die Knochenlaengen des Storm-4-
# Skeletts (Hals/Wirbel/Schluesselbein/Kopf bis 6 cm, Unterarm/Hand bis 7,5 cm anders als das Zielmodell). Fuer diese
# Knochen Ort = Ruhelage des Zielmodells + Bewegung der Animation (Atmen); Becken/Beine bleiben Storm 4 (Bodenkontakt).
MODEL_LEN = ("spine", "neck", "head", "clavicle", "upperarm", "forearm", "hand", "finger")


def model_len_bone(s):
    w = s.strip()
    return any(w.startswith(k) or w.startswith("l " + k) or w.startswith("r " + k) for k in MODEL_LEN)
# Connections-Familien in sta_mob_mdl (je 3 Farben, Haar a/b/c je 3 Farben)
CO_FAMS = {"kboy01", "kboy02", "kgir01", "kgir02", "kmen01", "kmen02", "kmen03", "kmen04",
           "kwma01", "kwma02", "kwma03", "kwma04"}


# ---------------- Mathe ----------------
def qmul(a, b):
    ax, ay, az, aw = a
    bx, by, bz, bw = b
    return (aw * bx + ax * bw + ay * bz - az * by, aw * by - ax * bz + ay * bw + az * bx,
            aw * bz + ax * by - ay * bx + az * bw, aw * bw - ax * bx - ay * by - az * bz)


def conj(q):
    return (-q[0], -q[1], -q[2], q[3])


def qrot(q, v):
    return qmul(qmul(q, (v[0], v[1], v[2], 0.0)), conj(q))[:3]


def _ax(a, deg):
    h = math.radians(deg) / 2
    v = [0.0, 0.0, 0.0]
    v[a] = math.sin(h)
    return (v[0], v[1], v[2], math.cos(h))


def euler_raw(e):
    """Format-8-/Coord-Euler (Grad) -> gespeicherte Quaternion."""
    return qmul(qmul(_ax(2, -e[2]), _ax(1, -e[1])), _ax(0, -e[0]))


def _norm(q):
    n = math.sqrt(sum(v * v for v in q)) or 1.0
    return tuple(v / n for v in q)


def _q16(q):
    q = _norm(q)
    if q[3] < 0:
        q = tuple(-v for v in q)
    return struct.pack(">4h", *(max(-32768, min(32767, int(round(v * 16384)))) for v in q))


# ---------------- Storm-4-Parameter ----------------
def _bin_chunk(x, d, name):
    for pg in x.pages:
        for t, _p, na, pos, size in pg["chunks"]:
            if t == "nuccChunkBinary" and na == name:
                return d[pos + 12 + 4:pos + 12 + size]
    raise KeyError(name)


class S4Params:
    def __init__(self, adv_common: bytes):
        x = Xfbin.parse(adv_common)
        self.place_b = _bin_chunk(x, adv_common, "mobPlacementParam")
        self.look_b = _bin_chunk(x, adv_common, "mobLooksParam")
        self._looks()

    # Zeiger sind relativ zum Feld, Zeichenketten nullterminiert
    @staticmethod
    def _cs(b, o):
        return b[o:b.index(b"\0", o)].decode()

    def _sp(self, b, e):
        q = struct.unpack_from("<q", b, e)[0]
        return self._cs(b, e + q) if q and 0 < e + q < len(b) else ""

    def placements(self):
        b = self.place_b
        _ver, cnt, tp = struct.unpack_from("<IIQ", b, 0)
        t = 8 + tp
        groups = {}
        for i in range(cnt):
            e = t + 24 * i
            np_, n, lp = struct.unpack_from("<qqq", b, e)
            out = []
            for k in range(n):
                m = e + 16 + lp + 152 * k
                out.append(dict(look=self._sp(b, m + 0x38), anim=self._sp(b, m + 0x40), name=self._sp(b, m + 0x58),
                                pos=struct.unpack_from("<3f", b, m + 0x60), rot=struct.unpack_from("<f", b, m + 0x6c)[0]))
            groups[self._cs(b, e + np_)] = out
        return groups

    def _looks(self):
        b = self.look_b
        _ver, cnt, tp = struct.unpack_from("<IIQ", b, 0)
        self._t, self._cnt = 8 + tp, cnt
        # Namensfeld liegt am Ende des Vor-Eintrags: Eintrag i beginnt bei T + 0x50 * (i + 1)
        self.names = {self._sp(b, self._t + 0x50 * i + 0x50): i for i in range(cnt)}

    def look(self, nm):
        b = self.look_b
        if nm not in self.names:
            return None
        e = self._t + 0x50 * (self.names[nm] + 1)
        if e + 0x40 > len(b):
            return None
        pp = e + 0x38 + struct.unpack_from("<q", b, e + 0x38)[0]
        hr = struct.unpack_from("<q", b, pp + 0x18)[0]
        hair = None
        if hr:
            h = pp + 0x18 + hr
            hair = (self._sp(b, h), self._sp(b, h + 8), struct.unpack_from("<i", b, h + 0x10)[0], self._sp(b, h + 0x18))
        return dict(model=self._sp(b, e + 0x18), anim_file=self._sp(b, e + 0x20), body=self._sp(b, pp + 8),
                    col=struct.unpack_from("<i", b, pp + 0x10)[0], hair=hair, default_anim=self._sp(b, pp + 0x28),
                    fam=self._sp(b, pp + 0x48))


# ---------------- Modelle ----------------
class ClumpInfo:
    """Clump aus einer Modelldatei: Knochen (Name, Eltern, Ruhelage), Material-/Modell-Verweise, Pfad."""

    def __init__(self, data: bytes, name: str):
        x = Xfbin.parse(data)
        for pg in x.pages:
            for t, pa, na, pos, size in pg["chunks"]:
                if t == "nuccChunkClump" and na == name:
                    break
            else:
                continue
            break
        else:
            raise KeyError(name)
        refs = x.page_refs(pg)
        body = data[pos + 12:pos + 12 + size]
        n = struct.unpack_from(">H", body, 4)[0]
        parents = struct.unpack_from(">%dh" % n, body, 8)
        idx = struct.unpack_from(">%dI" % n, body, 8 + 2 * n)
        self.path, self.name = pa, name
        self.coords = [refs[i][2] for i in idx]
        assert all(refs[i][0] == "nuccChunkCoord" for i in idx), name
        self.parents = list(parents)
        bind = {}
        for t, p2, na, cpos, _sz in pg["chunks"]:
            if t == "nuccChunkCoord":
                v = struct.unpack_from(">9f", data, cpos + 12)
                bind[na] = (v[0:3], v[3:6], v[6:9])
        self.bind = [bind[c] for c in self.coords]
        own = [(t, na) for t, p2, na, _pos, _sz in pg["chunks"] if p2 == pa]
        self.materials = [na for t, na in own if t == "nuccChunkMaterial"]
        self.models = [na for t, na in own if t == "nuccChunkModel"]
        assert self.models, name

    def suffix(self, i):
        c = self.coords[i]
        return c.split("t0", 1)[1] if "t0" in c else c

    def index(self, suffix):
        for i in range(len(self.coords)):
            if self.suffix(i) == suffix:
                return i
        raise KeyError((self.name, suffix))


# ---------------- Storm-4-Animation ----------------
class S4Anim:
    def __init__(self, data: bytes, name: str):
        x = Xfbin.parse(data)
        pg, _pos, _size, body = km._anm_body(x, data, name)
        a = km.anm_parse(body)
        refs = x.page_refs(pg)
        self.frames = struct.unpack_from(">I", body, 0)[0] // 100
        self.head = struct.unpack_from(">IIHH", body, 0)
        names = [refs[2 + i][2] for i in a["clumps"][0]]
        self.cur = {}
        for e in a["ents"]:
            if e["fmt"] == 1 and e["cl"] == 0:
                nm = names[e["co"]]
                self.cur[nm.split("t0", 1)[1] if "t0" in nm else nm] = e["curves"]
        ne, nc, no, ncoord = struct.unpack_from(">H", body, 8)[0], *struct.unpack_from(">HHI", body, 12)
        q = 0x14
        for _ in range(nc):
            _ci, bm, mc = struct.unpack_from(">IHH", body, q)
            q += 8 + 4 * (bm + mc)
        q += 4 * no
        self.parent = {}
        for k in range(ncoord):
            c1, p1, c2, p2 = struct.unpack_from(">hHhH", body, q + 8 * k)
            if c1 == 0 and c2 == 0:
                sfx = lambda s: s.split("t0", 1)[1] if "t0" in s else s  # noqa: E731
                self.parent[sfx(names[p2])] = sfx(names[p1])

    @staticmethod
    def _interp(ks, t):
        for i in range(len(ks) - 1):
            if ks[i][0] <= t <= ks[i + 1][0]:
                u = (t - ks[i][0]) / ((ks[i + 1][0] - ks[i][0]) or 1)
                return [ks[i][j] * (1 - u) + ks[i + 1][j] * u for j in range(1, len(ks[i]))]
        return list(ks[-1][1:])

    def loc(self, s, f):
        h, d = self.cur[s][0]
        if h[1] in (5, 8):
            return struct.unpack_from(">3f", d, 0)
        assert h[1] == 6, h
        ks = [struct.unpack_from(">i3f", d, 16 * j) for j in range(h[2])]
        return self._interp([k for k in ks if k[0] >= 0], f * 100)

    def rot(self, s, f):
        """FK-Quaternion (= konj. gespeicherte)."""
        h, d = self.cur[s][1]
        if h[1] == 0x11:
            q = tuple(v / 16384 for v in struct.unpack_from(">4h", d, 8 * min(f, h[2] - 1)))
        elif h[1] == 0x0a:
            ks = [struct.unpack_from(">i4f", d, 20 * j) for j in range(h[2])]
            q = _norm(self._interp([k for k in ks if k[0] >= 0], f * 100))
        elif h[1] == 8:
            q = euler_raw(struct.unpack_from(">3f", d, 0))
        else:
            raise ValueError(h)
        return conj(_norm(q))

    def world(self, s, f):
        ch = [s]
        while ch[-1] in self.parent:
            ch.append(self.parent[ch[-1]])
        p, q = (0.0, 0.0, 0.0), (0.0, 0.0, 0.0, 1.0)
        for b in reversed(ch):
            lp = qrot(q, self.loc(b, f))
            p = (p[0] + lp[0], p[1] + lp[1], p[2] + lp[2])
            q = qmul(q, self.rot(b, f))
        return p, q


# ---------------- Anm bauen ----------------
def _c5(v):
    return [[0, 5, 1, 0], struct.pack(">3f", *v)]


def _cq(raw, curve=1):
    """Konstante Drehung wie nativ: Format 0x0a mit 2 Schluesseln (Bild 0 + Abschluss Bild -1).
    v29-Fehler: nur 1 Schluessel -> das Spiel las hinter der Kurve weiter -> zufaellige Drehungen (trall, Becken,
    Haarknochen): verdrehte Skelette, Haarteile wie Baelle/Besen, NPCs im Boden ("fehlen")."""
    q = struct.pack(">4f", *_norm(raw))
    return [[curve, 0x0a, 2, 0], struct.pack(">i", 0) + q + struct.pack(">i", -1) + q]


VIS = [[3, 11, 1, 0], struct.pack(">f", 1.0)]
# Materialeintraege (23 Kurven, Format 11) wie in den nativen sta_mob-Animationen (Koerper / Haar)
MAT_BODY = [0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 0, 0, 0, 0, 254, 11, 1, 1, 1, 1, 0]
MAT_HAIR = [0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 0, 0, 0, 0.12, 254, 11, 1, 1, 1, 1, 0]


def _mat(vals):
    return [[[i, 11, 1, 0], struct.pack(">f", v)] for i, v in enumerate(vals)]


def _curve_fix(c):
    """Storm-4-Kurve uebernehmen; Format 8 (Euler) als Format 0x0a (wie die nativen Connections-Mengen)."""
    h, d = c
    if h[1] == 8:
        return _cq(euler_raw(struct.unpack_from(">3f", d, 0)), h[0])
    return [list(h), d]


def _loc_model(c, bind, ref):
    """v48: Ortskurve auf die Ruhelage des Zielmodells verschieben (bind + Animation - Animation(Bild 0))."""
    h, d = c
    if h[1] == 6:
        out = bytearray(d)
        for j in range(h[2]):
            f, *v = struct.unpack_from(">i3f", d, 16 * j)
            struct.pack_into(">i3f", out, 16 * j, f, *(bind[k] + v[k] - ref[k] for k in range(3)))
        return [list(h), bytes(out)]
    assert h[1] in (5, 8), h
    return _c5(bind)


def _bind_ent(cl, co, b):
    pos, eul, scl = b
    return dict(cl=cl, co=co, fmt=1, curves=[_c5(pos), _cq(euler_raw(eul)), [[2, 5, 1, 0], struct.pack(">3f", *scl)], VIS])


def build_mob_anm(anm_name, anim: S4Anim, body: ClumpInfo, hair: ClumpInfo, head_bone="head01", head_ref=None):
    """head_ref: ClumpInfo mit dem Kopfknochen, falls body ihn nicht hat (Connections-kgir: kein head01 -> Ruhelage
    aus dem Storm-4-Modell; nativ gemessen: Haarwurzel = Kopf * (0.706, -0.024, 0.706, 0.025), passt dazu)."""
    """Anm-Rumpf + Verweisliste (typ, pfad, name) ab Index 2."""
    refs = []

    def add(t, p, n):
        refs.append((t, p, n))
        return len(refs) - 1

    blocks, pairs, ents = [], [], []
    for cl, ci in enumerate((body, hair) if hair else (body,)):
        c_i = add("nuccChunkClump", ci.path, ci.name)
        bm = [add("nuccChunkCoord", ci.path, c) for c in ci.coords] + \
             [add("nuccChunkMaterial", ci.path, m) for m in ci.materials]
        mc = [add("nuccChunkModel", ci.path, m) for m in ci.models]
        blocks.append(struct.pack(">IHH", c_i, len(bm), len(mc)) + struct.pack(">%dI" % (len(bm) + len(mc)), *bm, *mc))
        for i, p in enumerate(ci.parents):
            if p >= 0:
                pairs.append((cl, p, cl, i))
    nf = anim.frames

    # Vorwaertskinematik ueber die Hierarchie des Ziel-Clumps (Storm-4-Kurve oder Ruhelage je Knochen)
    def local(ci, i, f):
        s = ci.suffix(i)
        if ci is body and s in anim.cur:
            if model_len_bone(s):  # v48: Laenge des Zielmodells (wie _loc_model)
                p, r, b = anim.loc(s, f), anim.loc(s, 0), ci.bind[i][0]
                return (b[0] + p[0] - r[0], b[1] + p[1] - r[1], b[2] + p[2] - r[2]), anim.rot(s, f)
            return anim.loc(s, f), anim.rot(s, f)
        pos, eul, _sc = ci.bind[i]
        return pos, conj(euler_raw(eul))

    def world(ci, i, f, memo):
        if (i, f) not in memo:
            lp, lq = local(ci, i, f)
            if ci.parents[i] < 0:
                memo[(i, f)] = (tuple(lp), lq)
            else:
                pp, pq = world(ci, ci.parents[i], f, memo)
                r = qrot(pq, lp)
                memo[(i, f)] = ((pp[0] + r[0], pp[1] + r[1], pp[2] + r[2]), _norm(qmul(pq, lq)))
        return memo[(i, f)]

    def baked(trans):
        """trans(f) -> (Ort, FK-Quaternion) je Bild -> Kurven wie nativ (Ort n+2 Schluessel, letzter Bild -1)."""
        bp, bq = bytearray(), bytearray()
        for f in range(nf + 1):
            p, q = trans(f)
            bp += struct.pack(">i3f", f * 100, *p)
            bq += _q16(conj(q))
        bp += struct.pack(">i", -1) + bp[-12:]
        return [[[0, 6, nf + 2, 0], bytes(bp)], [[1, 0x11, nf + 1, 0], bytes(bq)], [[2, 5, 1, 0], struct.pack(">3f", 1, 1, 1)], VIS]

    def inverse_of(trans):
        def f_(f):
            p, q = trans(f)
            ip = qrot(conj(q), p)
            return (-ip[0], -ip[1], -ip[2]), conj(q)
        return f_

    memo = {}
    fixed = []
    # Koerper: Modellknoten (" body") = Umkehrung der Welt seines Elternknotens -> Welt = Objekt (wie nativ);
    # noetig, weil einige Storm-4-Modelle den Knoten an trall statt pelvis haengen (kgnn01).
    used = 0
    for i in range(len(body.coords)):
        s = body.suffix(i)
        if body.coords[i] in body.models and body.parents[i] >= 0:
            par = body.parents[i]
            ents.append(dict(cl=0, co=i, fmt=1, curves=baked(inverse_of(lambda f, par=par: world(body, par, f, memo)))))
        elif s in anim.cur:
            cv = [_curve_fix(c) for c in anim.cur[s]]
            if model_len_bone(s):
                assert cv[0][0][0] == 0, (s, cv[0][0])
                cv[0] = _loc_model(anim.cur[s][0], body.bind[i][0], anim.loc(s, 0))
                fixed.append(s)
            ents.append(dict(cl=0, co=i, fmt=1, curves=cv))
            used += 1
        else:
            ents.append(_bind_ent(0, i, body.bind[i]))
    for k in range(len(body.materials)):
        ents.append(dict(cl=0, co=len(body.coords) + k, fmt=4, curves=_mat(MAT_BODY)))
    # Haar: Wurzel = Welt(Kopf) * Ruhelage(head01) je Bild, Modellknoten = Umkehrung (wie nativ)
    if hair:
        sfx = [body.suffix(i) for i in range(len(body.coords))]
        if " " + head_bone in sfx:
            hb = body.index(" " + head_bone)
            root = lambda f: world(body, hb, f, memo)  # noqa: E731
        else:
            hpos, heul, _hs = head_ref.bind[head_ref.index(" " + head_bone)]
            par = body.index(head_ref.suffix(head_ref.parents[head_ref.index(" " + head_bone)]))
            hq = conj(euler_raw(heul))

            def root(f):
                p, q = world(body, par, f, memo)
                r = qrot(q, hpos)
                return (p[0] + r[0], p[1] + r[1], p[2] + r[2]), _norm(qmul(q, hq))
        node = next(i for i, c in enumerate(hair.coords) if c in hair.models)
        assert hair.parents[0] < 0 and hair.parents[node] == 0, (hair.name, hair.coords)
        for i in range(len(hair.coords)):
            if i == 0:
                ents.append(dict(cl=1, co=i, fmt=1, curves=baked(root)))
            elif i == node:
                ents.append(dict(cl=1, co=i, fmt=1, curves=baked(inverse_of(root))))
            else:
                ents.append(_bind_ent(1, i, hair.bind[i]))
        for k in range(len(hair.materials)):
            ents.append(dict(cl=1, co=len(hair.coords) + k, fmt=4, curves=_mat(MAT_HAIR)))
    head = struct.pack(">IIHHHHI", anim.frames * 100, 100, len(ents), 1, len(blocks), 0, len(pairs))
    head += b"".join(blocks) + b"".join(struct.pack(">hHhH", *p) for p in pairs)
    body_b = km.anm_build(dict(head=head, ents=ents))
    a2 = km.anm_parse(body_b)
    assert len(a2["ents"]) == len(ents)
    assert any("neck" in s for s in fixed) and any("clavicle" in s for s in fixed), (anm_name, fixed)
    return body_b, refs, used


# ---------------- xfbin schreiben ----------------
def build_xfbin(template: bytes, anms):
    """anms: [(name, anm_body, refs)] -> neue xfbin, je Anm eine Seite (Aufbau wie sta_mob_<gebiet>.xfbin)."""
    t = Xfbin.parse(template)
    x = Xfbin()
    x.head16, x.h_page, x.h_ver, x.h_unk = t.head16, t.h_page, t.h_ver, t.h_unk
    x.types, x.paths, x.names, x.maps, x.extras, x.map_idx, x.pages, x.tail = [], [], [], [], [], [], [], b""
    x._map("nuccChunkNull", "", "")
    first = True
    for name, body, refs in anms:
        page = [("nuccChunkNull", "", ""), ("nuccChunkAnm", "d\\nh\\mob\\%s.max" % name, name)] + refs + \
               [("nuccChunkPage", "", "Page0"), ("nuccChunkIndex", "", "index")]
        for r in page:
            x.map_idx.append(x._map(*r))
        for typ, pa, na in refs:
            ext = na
            if typ == "nuccChunkClump":  # Clump-Verweis traegt den Namen seines Modells (nativ)
                ext = next(n for t2, p2, n in refs if t2 == "nuccChunkModel" and p2 == pa)
            x.extras.append((x._idx(x.names, ext), x._map(typ, pa, na)))
        raw = bytearray()
        if first:
            raw += struct.pack(">IIHH", 0, 0, 0x79, 0xc0)  # Datei-Null (Map 0)
        raw += struct.pack(">IIHH", 0, 0, 0x7a, 0)
        raw += struct.pack(">IIHH", len(body), 1, 0x7a, 0) + body
        raw += struct.pack(">IIHH", 8, len(page) - 2, 0x7a, 0) + struct.pack(">II", len(page), len(refs))
        x.pages.append(dict(map_off=None, map_count=len(page), ext_off=None, ext_count=len(refs), raw=bytes(raw), chunks=[]))
        first = False
    out = x.serialize()
    y = Xfbin.parse(out)
    assert y.serialize() == out
    return out


# ---------------- v49: Innenraum (Bandai-Warenhaus sa70g) ----------------
SHOP_GROUP = "sa70g"
SHOP_OUT_FILE = "data/rpg/nh_mob_sa70g.xfbin"


def strip_anm_pages(data):
    """Storm-4-Modelldatei ohne ihre eigenen Animationsseiten. Verkaeuferin rshpbod1: rsh1ent0/nut0/nut1/out0/spk0
    verweisen extern auf die Requisite rbok01 (c\\rpg\\npc\\rop), die es in Connections nicht gibt. Gespielt wird nur
    die eigene Anm in SHOP_OUT_FILE (verweist auf Clump/Knochen/Modelle, die bleiben)."""
    x, y = Xfbin.parse(data), Xfbin.parse(data)
    y.pages, y.maps, y.map_idx, y.extras = [], [], [], []
    for pg in x.pages:
        if not any(c[0] == "nuccChunkAnm" for c in pg["chunks"]):
            y.append_page_from(x, pg)
    out = y.serialize()
    assert Xfbin.parse(out).serialize() == out
    return out


def build_area(s4_get, co_get, group=SHOP_GROUP, prefix="nh_shp_", log=print):
    """Alle Storm-4-Platzierungen eines Innenraums als Anm-Objekte (ohne Ausduennen). Anders als die Strassen-NPCs
    duerfen es Figuren ohne eigenes Haar mit eigener Animation sein: Verkaeuferin shop_sa70g_17 = Aussehen ksyn04 ->
    data/rpg/rshpbod1.xfbin (Clump rshpbod1) mit rrshp1bod1a.xfbin / rrshp1nut0 (Storm 4: Skelett = Modell).
    Ergebnis wie build(): (xfbin, {pfad: Storm-4-Modelldatei}, [NPC-Dicts fuer das Skript])."""
    par = S4Params(s4_get("data/rpg/WIN64/advCommonParam.xfbin"))
    files, anms, mobs = {}, [], []
    for m in par.placements()[group]:
        lk = par.look(m["look"])
        assert lk and m["pos"] != (0.0, 0.0, 0.0), (group, m)
        an = m["anim"] or lk["default_anim"]
        for f in (lk["model"], lk["hair"][0] if lk["hair"] else None):
            if f and f not in files:
                files[f] = strip_anm_pages(s4_get(f))  # v49: fremde Storm-4-Anims mit fehlenden Requisiten weg
        body = ClumpInfo(files[lk["model"]], lk["body"])
        hair, hbone = None, None
        if lk["hair"]:
            hfile, hclump, _hcol, hb = lk["hair"]
            hair, hbone = ClumpInfo(files[hfile], hclump), hb.split("t0 ", 1)[1]
        anim = S4Anim(s4_get(lk["anim_file"]), an)
        name = "%s%02d" % (prefix, len(anms))
        ab, refs, used = build_mob_anm(name, anim, body, hair, hbone, None)
        assert used >= 24, (name, an, body.name, used)
        anms.append((name, ab, refs))
        mobs.append(dict(name=name, pos=m["pos"], rot=m["rot"], look=m["look"], anim=an, body=body.name,
                         hair=hair.name if hair else "-", src="Storm 4", frames=anim.frames, walk=False, s4name=m["name"]))
    out = build_xfbin(co_get("data/sta/sta_mob/sta_mob_sa82a_area01.xfbin"), anms)
    log("  Laden %s: %s" % (group, ", ".join("%s = %s (%s, %s, %d Bilder) bei (%.0f, %.0f, %.0f) Drehung %.0f" % (
        m["name"], m["s4name"] or m["look"], m["body"], m["anim"], m["frames"], *m["pos"], m["rot"]) for m in mobs)))
    return out, files, mobs


# ---------------- Gesamtbau ----------------
def build(s4_get, co_get, log=print, walkers=()):
    """s4_get/co_get(pfad) -> Bytes. Ergebnis: (xfbin, {pfad: Storm-4-Modelldatei}, [NPC-Dicts fuer das Skript]).
    walkers: Laeufer aus mob_walk.build_walkers (Aussehen + Laufanimation; Ort/Drehung = Start des Rundwegs)."""
    par = S4Params(s4_get("data/rpg/WIN64/advCommonParam.xfbin"))
    groups = par.placements()
    mdl = co_get(CO_MDL)
    files, anim_files, clumps = {}, {}, {}
    anms, mobs, skipped, s4_only = [], [], {}, {}

    def clump(src, data, name):
        k = (src, name)
        if k not in clumps:
            clumps[k] = ClumpInfo(data, name)
        return clumps[k]

    def make(name, lk, an, look, pos, rot, walk=False):
        """Anm-Seite fuer ein Aussehen + Animation bauen (Koerper/Haar aus Connections- oder Storm-4-Modell)."""
        af = lk["anim_file"]
        if af not in anim_files:
            anim_files[af] = s4_get(af)
        anim = S4Anim(anim_files[af], an)
        fam, col = lk["fam"], lk["col"]
        hfile, hclump, hcol, hbone = lk["hair"]
        head_ref = None
        if fam in CO_FAMS:
            body = clump(CO_MDL, mdl, "sta_%s_%02dbod1" % (fam, col + 1))
            if not any(c.endswith(" " + hbone.split("t0 ", 1)[1]) for c in body.coords):
                if lk["model"] not in s4_only:
                    s4_only[lk["model"]] = s4_get(lk["model"])
                head_ref = clump(lk["model"], s4_only[lk["model"]], lk["body"])
            hair = clump(CO_MDL, mdl, "sta_%s%02d" % (hclump, hcol + 1))
            src = "Connections"
        else:
            for f in (lk["model"], hfile):
                if f not in files:
                    files[f] = s4_get(f)
            body = clump(lk["model"], files[lk["model"]], lk["body"])
            hair = clump(hfile, files[hfile], hclump)
            src = "Storm 4"
        ab, refs, used = build_mob_anm(name, anim, body, hair, hbone.split("t0 ", 1)[1], head_ref)
        assert used >= 24, (name, an, body.name, used)
        anms.append((name, ab, refs))
        return dict(name=name, pos=pos, rot=rot, look=look, anim=an, body=body.name, hair=hair.name, src=src,
                    frames=anim.frames, walk=walk)

    for area in AREAS:
        k_area = 0
        for m in groups[area]:
            if m["pos"] == (0.0, 0.0, 0.0):  # Platzhalter (nur fuer Ereignisse), Storm 4 zeigt sie nicht dort
                skipped["Platzhalter 0,0,0"] = skipped.get("Platzhalter 0,0,0", 0) + 1
                continue
            lk = par.look(m["look"])
            if not lk or not lk["anim_file"].startswith("data/rpg/x") or not lk["hair"]:
                skipped[m["look"] or "-"] = skipped.get(m["look"] or "-", 0) + 1
                continue
            k_area += 1
            if (k_area - 1) % KEEP_EVERY:  # v48: gleichmaessig ausduennen (Nachbarn liegen in der Liste beieinander)
                skipped["v48 ausgeduennt"] = skipped.get("v48 ausgeduennt", 0) + 1
                continue
            an = m["anim"] or lk["default_anim"]
            name = "nh_mob_%03d" % len(anms)
            mobs.append(make(name, lk, an, m["look"], m["pos"], m["rot"]))
    for w in walkers:
        lk = par.look(w["look"])
        assert lk and lk["anim_file"].startswith("data/rpg/x") and lk["hair"], w["look"]
        mobs.append(make(w["name"], lk, w["anim"], w["look"], w["pos"], w["rot"], walk=True))
    out = build_xfbin(co_get("data/sta/sta_mob/sta_mob_sa82a_area01.xfbin"), anms)
    n_co = sum(1 for m in mobs if m["src"] == "Connections")
    log("  NPCs: %d Menschen, davon %d laufend (%d Connections-Modelle, %d Storm-4-Modelle aus %d Dateien), %s, %.1f MB" %
        (len(mobs), sum(1 for m in mobs if m["walk"]), n_co, len(mobs) - n_co, len(files), OUT_FILE, len(out) / 1e6))
    log("  ohne NPC-Anm (Tiere/Gegenstaende/Story-Figuren): %s" % ", ".join("%s x%d" % kv for kv in sorted(skipped.items())))
    return out, files, mobs
