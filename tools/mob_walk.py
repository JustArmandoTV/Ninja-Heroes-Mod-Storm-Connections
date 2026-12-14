"""Laufende Bewohner fuer den Ninja-Heroes-Hub - alles aus Storm-4-Daten (advCommonParam.xfbin + Navigationsnetz).

Storm 4 (NSUNS4.exe 0x4f6cb4, Gebiet sa70a_area01 = Konoha):
  moveMobAreaNum      +0x30 Anzahl laufender Bewohner (60), +0x34 davon auf festen Laufwegen (25)
  mobLoiteringRootParam  je Laufweg 76 Byte: +0x30 Punkt A, +0x3c Punkt B (Welt, cm, z oben)
  mobLooksListParam   Aussehen-Liste fuer Laeufer: +0x30 Aussehen, +0x38 Laufanimation, +0x40 Tempo (cm je Bild;
                      an den Fuessen nachgemessen: xmenwlk00 2.8, xoldwlk00 0.93, xboywlk03 ~10)
  Navigationsnetz     data/navimesh/WIN64/nav_mesh_sa70a_area01.bin.xfbin (dataRegion.cpk), ganz Konoha
Umsetzung (Laufzeit-KI fehlt in Connections -> Wege vorab berechnet, DLL bewegt die Anm-Objekte je Bild):
  - 25 Pendler: A -> B -> A ueber das Netz (wie Storm-4-Laufwege)
  - 35 freie Laeufer: Rundgang ueber 5 zufaellige Laufweg-Endpunkte (Storm 4 ccAdvThinkMoveRootManager bildet
    Punktpaare i != j), Wege ueber das Netz, zurueck zum Start
  - Aussehen gleichverteilt aus der Liste, fester Zufallsstartwert -> jeder Bau gleich."""
import math
import random
import struct

import navmesh

AREA = "sa70a_area01"
NAV_FILE = "data/navimesh/WIN64/nav_mesh_sa70a_area01.bin.xfbin"
SEED = 7004
FREE_STOPS = 5        # Ziele je Rundgang
KEEP_EVERY = 2        # v48 (Test v47 "viel zu viele NPCs", Entscheidung ~100): jeden 2. Laeufer behalten (60 -> 30)
MIN_LEG = 1500.0      # cm, Mindestabstand zweier Ziele


def _bin_chunk(data, name):
    from xfbin_lib import Xfbin
    x = Xfbin.parse(data)
    for pg in x.pages:
        for t, _p, na, pos, size in pg["chunks"]:
            if t == "nuccChunkBinary" and na == name:
                return data[pos + 12 + 4:pos + 12 + size]
    raise KeyError(name)


def _groups(b):
    """Storm-4-Tabelle: Kopf (ver, Anzahl, Zeiger) + je Gruppe (Name, Anzahl, Liste) -> {Name: (Anzahl, Listenstart)}"""
    _ver, cnt, tp = struct.unpack_from("<IIQ", b, 0)
    t = 8 + tp
    out = {}
    for i in range(cnt):
        e = t + 24 * i
        np_, n, lp = struct.unpack_from("<qqq", b, e)
        out[_cs(b, e + np_)] = (n, e + 16 + lp)
    return out


def _cs(b, o):
    return b[o:b.index(b"\0", o)].decode()


def _sp(b, e):
    q = struct.unpack_from("<q", b, e)[0]
    return _cs(b, e + q) if q else ""


def read_params(adv_common: bytes):
    num = _bin_chunk(adv_common, "moveMobAreaNum")
    n, ls = _groups(num)[AREA]
    move_n, loiter_n = struct.unpack_from("<ii", num, ls + 0x30)
    rb = _bin_chunk(adv_common, "mobLoiteringRootParam")
    n, ls = _groups(rb)[AREA]
    roots = [(struct.unpack_from("<3f", rb, ls + 76 * k + 0x30), struct.unpack_from("<3f", rb, ls + 76 * k + 0x3c))
             for k in range(n)]
    lb = _bin_chunk(adv_common, "mobLooksListParam")
    n, ls = _groups(lb)[AREA]
    looks = []
    for k in range(n):
        o = ls + 72 * k
        looks.append(dict(look=_sp(lb, o + 0x30), anim=_sp(lb, o + 0x38), speed=struct.unpack_from("<f", lb, o + 0x40)[0]))
    return move_n, loiter_n, roots, looks


H_TOL = 0.25         # m: Weg unterteilen, wo die Netzhoehe (Detail-Dreiecke) so weit vom geraden Verlauf abweicht
SEG_MIN = 1.0        # m: kuerzester Unterabschnitt


def _nh(nav, p):
    """genaue Netzhoehe an p (Polygon mit der naechsten Hoehe)"""
    poly, q = nav.locate(p)
    return q[1] if poly is not None else p[1]


def _refine(nav, a, b, out, depth=0):
    """Rampen/Treppen: Mittelpunkt einfuegen, solange die Netzhoehe vom geraden Verlauf abweicht (Hoehenfuehrung fuer
    die DLL - sie sucht den Storm-4-Boden ab Netzhoehe + 1 m)."""
    if depth < 10 and math.hypot(b[0] - a[0], b[2] - a[2]) > SEG_MIN:
        m = ((a[0] + b[0]) / 2, (a[1] + b[1]) / 2, (a[2] + b[2]) / 2)
        h = _nh(nav, m)
        if abs(h - m[1]) > H_TOL:
            m = (m[0], h, m[2])
            _refine(nav, a, m, out, depth + 1)
            _refine(nav, m, b, out, depth + 1)
            return
    out.append(b)


def _wpath(nav, a, b):
    p = nav.path(navmesh.world_to_nav(a), navmesh.world_to_nav(b))
    if not p:
        return None
    p = [(q[0], _nh(nav, q), q[2]) for q in p]
    out = [p[0]]
    for i in range(len(p) - 1):
        _refine(nav, out[-1], p[i + 1], out)
    return [navmesh.nav_to_world(q) for q in out]


def _length(pts):
    return sum(math.hypot(pts[i + 1][0] - pts[i][0], pts[i + 1][1] - pts[i][1]) for i in range(len(pts) - 1))


def _join(legs):
    out = []
    for leg in legs:
        out.extend(leg if not out else leg[1:])
    return out


def build_walkers(adv_common: bytes, nav_bytes: bytes, log=print):
    """-> Liste Laeufer: dict(name, look, anim, speed, kind, pts=[(x, y, z)...] geschlossener Rundweg, start)"""
    move_n, loiter_n, roots, looks = read_params(adv_common)
    nav = navmesh.NavMesh(_bin_chunk(nav_bytes, "nav_mesh_" + AREA))
    rng = random.Random(SEED)
    walkers, lost = [], 0
    # Pendler: Storm 4 nimmt loiter_n der Laufwege (hier alle 25)
    use = list(range(len(roots)))
    if loiter_n < len(use):
        use = sorted(rng.sample(use, loiter_n))
    for k in use:
        a, b = roots[k]
        p = _wpath(nav, a, b)
        if not p:
            lost += 1
            continue
        walkers.append(dict(kind="Laufweg %d" % k, pts=_join([p, list(reversed(p))])))
    # freie Laeufer zwischen den Laufweg-Endpunkten
    ends = [r[0] for r in roots] + [r[1] for r in roots]
    for _ in range(max(0, move_n - loiter_n)):
        for _try in range(50):
            stops = [rng.randrange(len(ends))]
            while len(stops) < FREE_STOPS:
                c = rng.randrange(len(ends))
                if math.dist(ends[c][:2], ends[stops[-1]][:2]) >= MIN_LEG:
                    stops.append(c)
            legs = [_wpath(nav, ends[stops[i]], ends[stops[(i + 1) % len(stops)]]) for i in range(len(stops))]
            if all(legs):
                walkers.append(dict(kind="frei " + "-".join(map(str, stops)), pts=_join(legs)))
                break
        else:
            lost += 1
    for i, w in enumerate(walkers):
        lk = looks[rng.randrange(len(looks))]
        w.update(name="nh_walk_%02d" % i, look=lk["look"], anim=lk["anim"], speed=lk["speed"])
        w["start"] = rng.uniform(0.0, _length(w["pts"]))
    # v48: erst alle 60 wie bisher wuerfeln (Aussehen/Start der behaltenen bleiben gleich), dann jeden 2. behalten
    walkers = walkers[::KEEP_EVERY]
    total = sum(_length(w["pts"]) for w in walkers) / 100.0
    log("  Laeufer: %d (%d Laufwege, %d frei; Storm 4: %d/%d, v48 jeder %d.), Netz %d Polygone, Wege zusammen %.0f m%s" %
        (len(walkers), sum(1 for w in walkers if w["kind"].startswith("Laufweg")),
         sum(1 for w in walkers if w["kind"].startswith("frei")), move_n, loiter_n, KEEP_EVERY, nav.n, total,
         ", %d ohne Weg" % lost if lost else ""))
    return walkers


def start_pose(w):
    """Startort (x, y, z) und Drehung rz (Grad) am Startabstand; Storm-4-Bewohner blicken bei 0 Grad nach -Y."""
    pts, s = w["pts"], w["start"]
    for i in range(len(pts) - 1):
        a, b = pts[i], pts[i + 1]
        L = math.hypot(b[0] - a[0], b[1] - a[1])
        if s <= L or i == len(pts) - 2:
            f = 0.0 if L < 1e-6 else min(1.0, s / L)
            pos = tuple(a[k] + (b[k] - a[k]) * f for k in range(3))
            return pos, yaw_of(b[0] - a[0], b[1] - a[1])
        s -= L
    return pts[0], 0.0


def yaw_of(dx, dy):
    return math.degrees(math.atan2(dy, dx)) + 90.0


def c_header(walkers):
    """dll/nh_walk_gen.h: Rundwege (cm, z = Netzhoehe als Startwert) + je Laeufer Name, Tempo, Start."""
    pts, defs = [], []
    for w in walkers:
        defs.append((w["name"], len(pts), len(w["pts"]), w["speed"], w["start"], w["look"], w["anim"], w["kind"]))
        pts.extend(w["pts"])
    L = ["/* GENERIERT von tools/mob_walk.py (build_hub.py) - nicht von Hand aendern.",
         "   Laufende Bewohner (Storm 4 moveMobAreaNum/mobLoiteringRootParam/mobLooksListParam, nav_mesh_sa70a_area01):",
         "   je Laeufer geschlossener Rundweg (erster Punkt = letzter), Tempo in cm je Bild, Startabstand in cm. */",
         "#ifndef NH_WALK_GEN_H", "#define NH_WALK_GEN_H",
         "#define NH_WALK_N %d" % len(defs), "#define NH_WALK_PTS %d" % max(1, len(pts)),
         "typedef struct { const char *name; int first, n; float speed, start; } NhWalkDef;",
         "static const float nh_walk_pt[NH_WALK_PTS][3] = {"]
    L += ["    {%.1ff, %.1ff, %.1ff}," % p for p in pts] or ["    {0, 0, 0},"]
    L += ["};", "static const NhWalkDef nh_walk_def[%s] = {" % ("NH_WALK_N" if defs else "1")]
    L += ['    {"%s", %d, %d, %.2ff, %.1ff}, /* %s %s, %s */' % d for d in defs] or ['    {"", 0, 0, 0, 0},']
    L += ["};", "#endif", ""]
    return "\n".join(L)
