"""Renn-Animation aus dem Ninja-Welt-Turnier (Storm Revolution data/rpg/2knkbod1r.xfbin, Konohamaru = Kindergroesse)
auf ein Kind umbinden -> data/rpg/nh_<code>run.xfbin.

- Nur die gewuenschten Seiten (Seite 0 = 2knkdow0 bleibt immer drin: sie traegt den Datei-Anfangs-Null-Chunk).
- Umbenannt (2knk -> <code>) werden nur Clump, Knochen (wenn das Kind sie hat) und die Animationsnamen.
  Modelle/Materialien und fehlende Knochen bleiben bei Konohamaru: dessen Skelett data/spc/2knkbod1.xfbin wird mit
  geladen, damit jeder Verweis aufloesbar ist (v23: Modell-/Material-Spuren auf der Figur -> Kopf weg, Streckung).
"""
from xfbin_lib import Xfbin

KEEP_TYPES = ("nuccChunkNull", "nuccChunkPage", "nuccChunkIndex")


def subset(src: bytes, anms) -> bytes:
    x = Xfbin.parse(src)
    y = Xfbin.parse(src)
    y.pages, y.maps, y.map_idx, y.extras = [], [], [], []
    for i, pg in enumerate(x.pages):
        an = [c[2] for c in pg["chunks"] if c[0] == "nuccChunkAnm"]
        if i == 0 or any(a in anms for a in an):
            y.append_page_from(x, pg)
    out = y.serialize()
    assert Xfbin.parse(out).serialize() == out
    return out


def anim_models(src: bytes, anm: str) -> list:
    """Modelle, die eine Animation zeichnet (Modellverweise ihrer Seite), z. B. <code>nut0 aus <code>bod1r.xfbin."""
    x = Xfbin.parse(src)
    for pg in x.pages:
        if anm in [c[2] for c in pg["chunks"] if c[0] == "nuccChunkAnm"]:
            return [n for t, p, n in x.page_refs(pg) if t == "nuccChunkModel"]
    raise KeyError(anm)


def model_map(src: bytes, frm: str, code: str, kid_defs: set, kid_models: list) -> dict:
    """Modellliste der Animation = Teile, die gezeichnet werden (v24: Konohamaru-Modelle -> Kind unsichtbar).
    Jedes Modell der Quelle -> gleichnamiges Kindmodell, Rest -> uebrige Kindmodelle (Wimpern, Faecher ...)."""
    x = Xfbin.parse(src)
    srcm = []
    for t, p, n in x.maps:
        if x.types[t] == "nuccChunkModel" and (x.paths[p], x.names[n]) not in srcm:
            srcm.append((x.paths[p], x.names[n]))
    keys = {k[2]: k for k in kid_defs if k[0] == "nuccChunkModel"}
    out, used = {}, set()
    for pth, nm in srcm:
        c = nm.replace(frm, code)
        if c in kid_models and c in keys:
            out[(pth, nm)] = keys[c]; used.add(c)
    rest = [m for m in kid_models if m not in used and m in keys]
    body = keys[code + "00t0 body"]
    for pth, nm in srcm:
        if (pth, nm) not in out:
            out[(pth, nm)] = keys[rest.pop(0)] if rest else body
    return out, rest


def retarget(src: bytes, frm: str, code: str, kid_defs: set, models: dict = None) -> bytes:
    x = Xfbin.parse(src)

    def idx(lst, v):
        if v not in lst:
            lst.append(v)
        return lst.index(v)
    maps = []
    for t, p, n in x.maps:
        tn, pn, nn = x.types[t], x.paths[p], x.names[n]
        cand = (tn, pn.replace(frm, code), nn.replace(frm, code))
        if tn == "nuccChunkAnm":  # eigener, eindeutiger Name: 2knkrun0 -> <code>nhrun0
            cand = (tn, pn.replace(frm, code + "nh"), nn.replace(frm, code + "nh"))
            maps.append((t, idx(x.paths, cand[1]), idx(x.names, cand[2])))
        elif tn == "nuccChunkModel" and models and (pn, nn) in models:
            k = models[(pn, nn)]
            maps.append((t, idx(x.paths, k[1]), idx(x.names, k[2])))
        elif tn in ("nuccChunkClump", "nuccChunkCoord") and cand in kid_defs:
            maps.append((t, idx(x.paths, cand[1]), idx(x.names, cand[2])))
        else:
            maps.append((t, p, n))
    x.maps = maps
    out = x.serialize()
    assert Xfbin.parse(out).serialize() == out
    return out


def rename_anms(src: bytes, names: dict) -> bytes:
    """v48: Animationen umbenennen (Name und Pfad), z. B. 1nrtrun1 -> 1nrtnhspr0 - eigene, eindeutige Namen wie beim
    Rennen (retarget), damit nichts mit den gleichnamigen Animationen der geladenen <code>bod1c.xfbin zusammenfaellt."""
    x = Xfbin.parse(src)
    maps = []
    for t, p, n in x.maps:
        tn, pn, nn = x.types[t], x.paths[p], x.names[n]
        if tn == "nuccChunkAnm" and nn in names:
            np_, nn2 = pn.replace(nn, names[nn]), names[nn]
            if np_ not in x.paths:
                x.paths.append(np_)
            if nn2 not in x.names:
                x.names.append(nn2)
            maps.append((t, x.paths.index(np_), x.names.index(nn2)))
        else:
            maps.append((t, p, n))
    x.maps = maps
    out = x.serialize()
    y = Xfbin.parse(out)
    assert y.serialize() == out
    got = {c[2] for pg in y.pages for c in pg["chunks"] if c[0] == "nuccChunkAnm"}
    assert set(names.values()) <= got and not (set(names) & got), (sorted(got), names)
    return out


def page_ext_errors(x, data: bytes, pg) -> list:
    """v47 (Absturz v46 beim Gehen, nuccAnm 0x12aef20): Das Spiel loest die Verweise einer Anim-Seite ueber die
    Extra-Verweise auf - Eintrag i = Anim-Index i = Map-Eintrag i + 2 (0 Null, 1 die Animation; die Seite endet mit
    nuccChunkPage + nuccChunkIndex, Extra-Anzahl = Map-Anzahl - 4). Jeder Index im Clump-Block muss < Extra-Anzahl sein."""
    err = []
    refs = x.page_refs(pg)
    n, e = pg["map_count"], pg["ext_count"]
    if [r[0] for r in refs[-2:]] != ["nuccChunkPage", "nuccChunkIndex"]:
        err.append("Seite endet nicht mit Page/Index: %s" % (refs[-2:],))
    if e not in (0, n - 4):  # 0: Anim ohne Verweise (Storm-4-Kamera sa70h_campos_id16)
        err.append("Extra-Anzahl %d != Map-Anzahl %d - 4" % (e, n))
    for i in range(min(e, n - 2)):
        _na, mg = x.extras[pg["ext_off"] + i]
        if mg != x.map_idx[pg["map_off"] + 2 + i]:
            err.append("Extra %d zeigt auf Map %d statt %d" % (i, mg, x.map_idx[pg["map_off"] + 2 + i]))
            break
    for t, _pa, na, pos, size in pg["chunks"]:
        if t != "nuccChunkAnm":
            continue
        body = data[pos + 12:pos + 12 + size]
        nc = struct.unpack_from(">H", body, 12)[0]
        p = 0x14
        for _ in range(nc):
            ci, bm, mc = struct.unpack_from(">IHH", body, p)
            ids = (ci,) + struct.unpack_from(">%dI" % (bm + mc), body, p + 8)
            hi = [v for v in ids if v >= e]
            if hi:
                err.append("%s: Index %d >= Extra-Anzahl %d" % (na, max(hi), e))
            p += 8 + 4 * (bm + mc)
    return err


def check(out: bytes, code: str, defs: set):
    """Jeder Verweis aufloesbar (defs = Kind + geladene Hilfsdateien), Clump der Animationen = Kind,
    v47: Extra-Verweise passen zu den Map-Eintraegen (page_ext_errors)."""
    y = Xfbin.parse(out)
    miss, clumps = set(), set()
    for pg in y.pages:
        if any(c[0] == "nuccChunkAnm" for c in pg["chunks"]):
            err = page_ext_errors(y, out, pg)
            assert not err, (code, err[:3])
        refs = [r for r in y.page_refs(pg) if r[0] not in KEEP_TYPES and r[0] != "nuccChunkAnm"]
        miss |= {r for r in refs if r not in defs}
        if any(c[0] == "nuccChunkAnm" and not c[2].endswith("dow0") for c in pg["chunks"]):
            clumps |= {r[2] for r in refs if r[0] == "nuccChunkClump"}
    assert not miss and clumps == {code + "bod1"}, (code, sorted(miss)[:5], clumps)
    return len([a for pg in y.pages for a in pg["chunks"] if a[0] == "nuccChunkAnm"])


# ---------------- Knochenlaengen (v26: Kinder beim Rennen gestreckt) ----------------
# Anm-Chunk (Version 121): Kopf >IIHHHHI (Laenge, Bildgroesse, Eintraege, Schleife, Clumps, Andere, Koord-Paare),
# Clump-Block (>IHH + Indizes), Andere (u32), Koord-Paare (8 Byte), dann je Eintrag >hHHH (Clump, Koord, Art, Kurven)
# + Kurvenkoepfe >HHHH (Kurve 0 Ort/1 Drehung/2 Groesse/3 Sichtbar, Format, Schluessel, -) + Daten (4-Byte-ausgerichtet).
# Die Ortskurven (Knochenlaengen) sind Konohamarus -> Kind gestreckt. Ersatz: Ort aus der kindeigenen Steh-Animation
# <kind>nut0; bewegte Ortskurven (Becken-Wippen) = Lauf - Konohamaru-Ruhe + Kind-Ruhe.
import struct

# 0x10 = Groesse 3 x int16 (6 Byte; Kurvenkopf Feld 4 = Datenlaenge bestaetigt, Storm-4-NPC-Animationen)
KEY_SIZE = {0x05: 12, 0x06: 16, 0x08: 12, 0x0a: 20, 0x0b: 4, 0x0c: 8, 0x0d: 2, 0x0e: 6, 0x0f: 8, 0x10: 6,
            0x11: 8, 0x12: 3, 0x13: 4, 0x14: 3, 0x15: 12, 0x16: 4, 0x17: 4, 0x18: 4}


def anm_parse(body):
    ne, nc, no, ncoord = struct.unpack_from(">H", body, 8)[0], *struct.unpack_from(">HHI", body, 12)
    p, clumps = 0x14, []
    for _ in range(nc):  # je Clump: Knochen/Materialien, dann Modelle
        ci, bm, mc = struct.unpack_from(">IHH", body, p)
        clumps.append(struct.unpack_from(">%dI" % bm, body, p + 8))
        p += 8 + 4 * (bm + mc)
    bones = clumps[0]
    p += 4 * no + 8 * ncoord
    head, ents = body[:p], []
    for _ in range(ne):
        cl, co, fmt, cc = struct.unpack_from(">hHHH", body, p)
        hd = [list(struct.unpack_from(">HHHH", body, p + 2 + 6 + 8 * i)) for i in range(cc)]
        p += 8 + 8 * cc
        cv, pads = [], []
        for h in hd:
            n = KEY_SIZE[h[1]] * h[2]
            cv.append([h, body[p:p + n]])
            pads.append(body[p + n:(p + n + 3) & ~3])  # v48: Fuellbytes nicht immer 0 (1hntrun1: e383)
            p = (p + n + 3) & ~3
        ents.append(dict(cl=cl, co=co, fmt=fmt, curves=cv, pads=pads))
    assert p == len(body), (p, len(body))
    return dict(head=head, bones=bones, clumps=clumps, ents=ents)


def anm_build(a):
    out = bytearray(a["head"])
    for e in a["ents"]:
        out += struct.pack(">hHHH", e["cl"], e["co"], e["fmt"], len(e["curves"]))
        for h, _d in e["curves"]:
            out += struct.pack(">HHHH", *h)
        pads = e.get("pads") or []
        for i, (_h, d) in enumerate(e["curves"]):
            out += d
            n = -len(out) % 4
            out += pads[i] if i < len(pads) and len(pads[i]) == n else bytes(n)
    return bytes(out)


def _rest(curve):
    """Ruhe-Ort (erster Schluessel) einer Ortskurve."""
    h, d = curve
    if h[1] in (0x05, 0x08, 0x15):
        return struct.unpack_from(">3f", d, 0)
    if h[1] == 0x06:
        return struct.unpack_from(">3f", d, 4)
    raise ValueError(h)


def _anm_body(x, data, name):
    for pg in x.pages:
        for t, _pa, na, pos, size in pg["chunks"]:
            if t == "nuccChunkAnm" and na == name:
                return pg, pos, size, data[pos + 12:pos + 12 + size]
    raise KeyError(name)


def _bone_base(x, pg, a, body):
    """Anm-Indizes zaehlen ab Map-Eintrag 2 (0 = Null, 1 = die Animation selbst): Clump-Index 0 -> refs[2].
    v27-Fehler: ohne diesen Versatz bekamen Knochen die Laenge eines anderen Knochens -> Arme/Beine rutschten."""
    refs = x.page_refs(pg)
    ci = struct.unpack_from(">I", body, 0x14)[0]
    base = 2
    assert refs[base + ci][0] == "nuccChunkClump", refs[:4]
    return refs, base


def _locs(x, pg, a, body):
    """Knochenname -> Ortskurve."""
    refs, base = _bone_base(x, pg, a, body)
    out = {}
    for e in a["ents"]:
        if e["fmt"] == 1 and e["cl"] >= 0:
            for c in e["curves"]:
                if c[0][0] == 0:
                    out[refs[base + a["clumps"][e["cl"]][e["co"]]][2]] = c
    return out


def skel_pos(skel: bytes) -> dict:
    """Ruhelage (Ort relativ zum Elternknochen) aller Knochen aus der Skelett-Datei data/spc/<code>bod1.xfbin:
    nuccChunkCoord = Ort 3f, Drehung 3f, Groesse 3f, ..."""
    x = Xfbin.parse(skel)
    out = {}
    for pg in x.pages:
        for t, _pa, na, pos, _sz in pg["chunks"]:
            if t == "nuccChunkCoord":
                out[na] = struct.unpack_from(">3f", skel, pos + 12)
    return out


def _replace_anm(x, pg, pos, size, body, nb):
    raw = pg["raw"]
    base_off = 0
    for p2 in x.pages:
        if p2 is pg:
            break
        base_off += len(p2["raw"])
    rel = pos - (x.chunk_start + base_off)
    assert raw[rel + 12:rel + 12 + size] == body
    hdr = bytearray(raw[rel:rel + 12])
    struct.pack_into(">I", hdr, 0, len(nb))
    pg["raw"] = raw[:rel] + bytes(hdr) + nb + raw[rel + 12 + size:]
    out = x.serialize()
    assert Xfbin.parse(out).serialize() == out
    return out


def fix_bone_lengths(run: bytes, anm: str, code: str, kid_skel: bytes, src_skel: bytes, frm: str):
    """Ortskurven der (umgebundenen) Lauf-Animation auf die Knochenlaengen des Kindes bringen:
    neu = alt - Ruhelage Konohamaru + Ruhelage Kind (Skelett-Dateien). Konstante Orte werden so genau die
    Kind-Ruhelage, bewegte (Becken-Wippen) behalten ihre Bewegung."""
    x = Xfbin.parse(run)
    pg, pos, size, body = _anm_body(x, run, anm)
    a = anm_parse(body)
    assert anm_build(a) == body
    kid, src = skel_pos(kid_skel), skel_pos(src_skel)
    refs, base = _bone_base(x, pg, a, body)
    n_const = n_move = n_keep = 0
    for e in a["ents"]:
        if e["fmt"] != 1 or e["cl"] != 0:
            continue
        bone = refs[base + a["bones"][e["co"]]][2]
        k, s0 = kid.get(bone), src.get(bone.replace(code, frm))
        for c in e["curves"]:
            if c[0][0] != 0:
                continue
            if k is None or s0 is None or c[0][1] not in (0x05, 0x06):
                n_keep += 1
                continue
            d = bytearray(c[1])
            if c[0][1] == 0x05:
                v = struct.unpack_from(">3f", d, 0)
                struct.pack_into(">3f", d, 0, *(v[j] - s0[j] + k[j] for j in range(3)))
                n_const += 1
            else:
                for i in range(c[0][2]):
                    f, *v = struct.unpack_from(">i3f", d, 16 * i)
                    struct.pack_into(">i3f", d, 16 * i, f, *(v[j] - s0[j] + k[j] for j in range(3)))
                n_move += 1
            c[1] = bytes(d)
    return _replace_anm(x, pg, pos, size, body, anm_build(a)), (n_const, n_move, n_keep)


def add_models(data: bytes, anm: str, models: list) -> bytes:
    """v46: weitere Modelle in die Zeichenliste einer Animation eintragen (Geh-Quelle 1cmnwlk0 kennt nur '1cmn00t0 body'
    -> Kopf, Haare, Augen ... des Kindes fehlten beim Gehen). models = [(typ, pfad, name)] (Kind-Definitionen).
    Die Seite der Animation muss die letzte Seite sein (nach subset() der Fall).
    v47 (Absturz v46 beim ersten Gehen, nuccAnm 0x12aef20 Modell-Schleife): wie in den Original-Dateien stehen die neuen
    Map-Eintraege VOR nuccChunkPage/nuccChunkIndex, und jeder bekommt einen Extra-Verweis (das Spiel loest Anim-Index i
    ueber Extra i auf; v46 hing die Modelle nur hinten an die Map-Liste -> Index hinter dem Extra-Ende -> Absturz).
    Angepasst: Map-Liste, Extra-Liste, nuccChunkPage (Map- und Extra-Anzahl, eigener Map-Index im Chunk-Kopf) und der
    Clump-Block der Animation (Modell-Index = alte Extra-Anzahl + j)."""
    if not models:
        return data
    x = Xfbin.parse(data)
    pg, pos, size, body = _anm_body(x, data, anm)
    assert pg is x.pages[-1] and not x.tail, "Animationsseite muss die letzte Seite sein"
    assert not page_ext_errors(x, data, pg), page_ext_errors(x, data, pg)
    n0, e0, mo, eo = pg["map_count"], pg["ext_count"], pg["map_off"], pg["ext_off"]
    assert e0 == n0 - 4 and mo + n0 == len(x.map_idx) and eo + e0 == len(x.extras)
    k = len(models)
    new = [x._map(t, p, n) for t, p, n in models]
    x.map_idx[mo + n0 - 2:mo + n0 - 2] = new                       # vor Page/Index
    for (_t, _p, n), m in zip(models, new):
        x.extras.append((x._idx(x.names, n), m))                 # Name wie im Original = Modellname
    pg["map_count"], pg["ext_count"] = n0 + k, e0 + k
    # Clump-Block 0: ci, bm, mc, Knochen, Modelle -> neue Modelle hinten an (Anim-Index = Extra-Index)
    nc = struct.unpack_from(">H", body, 12)[0]
    assert nc >= 1
    ci, bm, mc = struct.unpack_from(">IHH", body, 0x14)
    end = 0x14 + 8 + 4 * (bm + mc)
    nb = bytearray(body[:end]) + b"".join(struct.pack(">I", e0 + j) for j in range(k)) + body[end:]
    struct.pack_into(">IHH", nb, 0x14, ci, bm, mc + k)
    base_off = sum(len(p2["raw"]) for p2 in x.pages[:-1])
    raw = bytearray(pg["raw"])
    rel = pos - (x.chunk_start + base_off)
    assert raw[rel + 12:rel + 12 + size] == body
    struct.pack_into(">I", raw, rel, len(nb))
    raw[rel + 12:rel + 12 + size] = nb
    # nuccChunkPage = letzter Chunk der Seite: Kopf u32 Groesse, u32 Map-Index (Seite), Body u32 Map-/Extra-Anzahl
    t, _pa, _na, ppos, psz = pg["chunks"][-1]
    assert t == "nuccChunkPage"
    prel = ppos - (x.chunk_start + base_off) + len(nb) - size
    assert struct.unpack_from(">I", raw, prel + 4)[0] == n0 - 2
    assert struct.unpack_from(">II", raw, prel + 12) == (n0, e0)
    struct.pack_into(">I", raw, prel + 4, n0 - 2 + k)
    struct.pack_into(">II", raw, prel + 12, n0 + k, e0 + k)
    pg["raw"] = bytes(raw)
    out = x.serialize()
    y = Xfbin.parse(out)
    ypg = y.pages[-1]
    assert y.serialize() == out and ypg["map_count"] == n0 + k and ypg["ext_count"] == e0 + k
    refs = y.page_refs(ypg)
    assert refs[n0 - 2:n0 - 2 + k] == list(models), (refs[n0 - 2:], models)
    assert [r[0] for r in refs[-2:]] == ["nuccChunkPage", "nuccChunkIndex"]
    assert [c[0] for c in ypg["chunks"]] == [c[0] for c in pg["chunks"]]   # Chunk-Koepfe weiter aufloesbar
    err = page_ext_errors(y, out, ypg)
    assert not err, err
    return out


def slow_down(run: bytes, anm: str, factor: float):
    """Animation um factor verlangsamen (v28: 18-Bilder-Lauf viel zu schnell). Laenge und Schluessel-Bilder (Formate mit
    Bildnummer, Takt 100 je Bild) werden gestreckt; Kurven mit einem Schluessel je Bild (0x11: Quaternion 4 x int16 /
    16384) werden neu abgetastet (normierte lineare Mischung)."""
    x = Xfbin.parse(run)
    pg, pos, size, body = _anm_body(x, run, anm)
    a = anm_parse(body)
    assert anm_build(a) == body
    ln = struct.unpack_from(">I", a["head"], 0)[0]
    frames = ln // 100
    nf = int(round(frames * factor))
    head = bytearray(a["head"])
    struct.pack_into(">I", head, 0, nf * 100)
    a["head"] = bytes(head)
    for e in a["ents"]:
        for c in e["curves"]:
            h, d = c
            if h[2] <= 1:
                continue
            if h[1] in (0x06, 0x0a):  # Bildnummer (int) vorn
                ks = KEY_SIZE[h[1]]
                d = bytearray(d)
                last = -1
                for i in range(h[2]):
                    f = struct.unpack_from(">i", d, ks * i)[0]
                    if f >= 0:
                        nfr = int(round(f * factor / 100.0)) * 100
                        assert nfr > last
                        last = nfr
                        struct.pack_into(">i", d, ks * i, nfr)
                c[1] = bytes(d)
            elif h[1] == 0x11:
                q = [struct.unpack_from(">4h", d, 8 * i) for i in range(h[2])]
                n = int(round((h[2] - 1) * factor)) + 1
                out = bytearray()
                for i in range(n):
                    t = min(i / factor, h[2] - 1)
                    i0 = int(t); i1 = min(i0 + 1, h[2] - 1); u = t - i0
                    a0, a1 = q[i0], q[i1]
                    if sum(a0[j] * a1[j] for j in range(4)) < 0:
                        a1 = tuple(-v for v in a1)
                    m = [a0[j] * (1 - u) + a1[j] * u for j in range(4)]
                    nrm = sum(v * v for v in m) ** 0.5 or 1.0
                    out += struct.pack(">4h", *(max(-32768, min(32767, int(round(v / nrm * 16384)))) for v in m))
                c[0] = [h[0], h[1], n, 8 * n]
                c[1] = bytes(out)
            elif h[1] == 0x10:  # v48 (Duell-Rennen Kiba/Hinata): Groesse 3 x int16 je Bild, linear neu abtasten
                assert h[2] <= frames + 1, (anm, h[2], frames)
                v = [struct.unpack_from(">3h", d, 6 * i) for i in range(h[2])]
                n = int(round((h[2] - 1) * factor)) + 1
                out = bytearray()
                for i in range(n):
                    t = min(i / factor, h[2] - 1)
                    i0 = int(t); i1 = min(i0 + 1, h[2] - 1); u = t - i0
                    out += struct.pack(">3h", *(max(-32768, min(32767, int(round(v[i0][j] * (1 - u) + v[i1][j] * u))))
                                               for j in range(3)))
                c[0] = [h[0], h[1], n, 6 * n]
                c[1] = bytes(out)
            else:
                raise ValueError("Format %x mit %d Schluesseln nicht unterstuetzt" % (h[1], h[2]))
    return _replace_anm(x, pg, pos, size, body, anm_build(a)), nf
