"""Storm-4-Navigationsnetz (Recast/Detour, data/navimesh/WIN64/nav_mesh_<gebiet>.bin.xfbin) lesen + Wege suchen.

Aufbau des Binaerteils (nuccChunkBinary):
  int 2, int 1, int Kachelzahl, dtNavMeshParams (orig xyz, Kachelbreite, -hoehe, maxTiles, maxPolys)  = 40 Byte
  je Kachel: uint32 tileRef, int32 Groesse, Detour-Kacheldaten ("VAND" = DT_NAVMESH_MAGIC, Version 7)
  danach ein Tile-Cache-Teil (Hindernisse, "MeshType Obstacle") - nicht gebraucht.
Detour-Kachel: dtMeshHeader (100 Byte), Ecken (3 f), Polygone (32 Byte: firstLink, 6 Ecken, 6 Nachbarn, Flags,
  Eckenzahl, Gebiet/Typ), Links, Detail-Meshes, Detail-Ecken, Detail-Dreiecke, BV-Baum, Off-Mesh-Verbindungen.
  Nachbar 0 = Wand, 1..n = Polygon n-1 derselben Kachel, 0x8000|Seite = Kachelrand (0 x+, 2 z+, 4 x-, 6 z-).
Koordinaten: Netz in Metern, y oben; Storm-4-Welt in cm, z oben:  Netz (x, y, z) = (X, Z, -Y) / 100
  (eindeutig aus den Grenzen: Netz-y -3.8..18.8 m = Bodenhoehen, Netz-z -453..152 m = Strasse Y 3..370 m).
Wege: A* ueber die Polygone (Kosten = Weg ueber die Kantenmitten), dann Trichter-Algorithmus (string pulling)."""
import heapq
import math
import struct

DT_EXT_LINK = 0x8000
CLIMB = 0.9  # m, walkableClimb der Kacheln (Hoehenabstand an Kachelraendern)


def world_to_nav(p):
    return (p[0] / 100.0, p[2] / 100.0, -p[1] / 100.0)


def nav_to_world(p):
    return (p[0] * 100.0, -p[2] * 100.0, p[1] * 100.0)


def _a4(n):
    return (n + 3) & ~3


class NavMesh:
    def __init__(self, body: bytes):
        _v, _one, ntiles = struct.unpack_from("<3i", body, 0)
        self.orig = struct.unpack_from("<3f", body, 12)
        self.tile_w, self.tile_h = struct.unpack_from("<2f", body, 24)
        self.verts = []      # je Polygon: Liste der Ecken (x, y, z)
        self.tile = []       # je Polygon: (tx, ty)
        self.adj = []        # je Polygon: Liste (Nachbar, Portal links, Portal rechts)
        self.dtri = []       # je Polygon: Detail-Dreiecke [(a, b, c)] (genaue Bodenhoehe)
        ext = []             # Randkanten: (Seite, Poly, a, b)
        o = 40
        for _ in range(ntiles):
            _ref, size = struct.unpack_from("<Ii", body, o)
            o += 8
            d = body[o:o + size]
            o += size
            assert d[:4] == b"VAND", "keine Detour-Kachel"
            h = struct.unpack_from("<4s4iI9i3f3f3ff", d, 0)
            assert h[1] == 7, "Detour-Version %d" % h[1]
            tx, ty = h[2], h[3]
            npoly, nvert, nlink, ndm, ndv, ndt = h[6], h[7], h[8], h[9], h[10], h[11]
            p = 100
            tv = [struct.unpack_from("<3f", d, p + 12 * i) for i in range(nvert)]
            p = _a4(p + 12 * nvert)
            # Detail-Meshes (dtPolyDetail 12 Byte: vertBase, triBase, vertCount, triCount), -Ecken, -Dreiecke (4 Byte)
            pdm = _a4(p + 32 * npoly) + 12 * nlink
            pdv = _a4(pdm + 12 * ndm)
            pdt = _a4(pdv + 12 * ndv)
            dverts = [struct.unpack_from("<3f", d, pdv + 12 * i) for i in range(ndv)]
            base = len(self.verts)
            for i in range(npoly):
                q = p + 32 * i
                vs = struct.unpack_from("<6H", d, q + 4)
                ns = struct.unpack_from("<6H", d, q + 16)
                vc, at = d[q + 30], d[q + 31]
                self.tile.append((tx, ty))
                if at >> 6 == 1:   # Off-Mesh-Verbindung (hier keine), kein begehbares Polygon
                    self.verts.append([])
                    self.adj.append([])
                    self.dtri.append([])
                    continue
                pv = [tv[vs[j]] for j in range(vc)]
                self.verts.append(pv)
                tris = []
                if i < ndm:
                    vb, tb, dvc, dtc = struct.unpack_from("<IIBB", d, pdm + 12 * i)
                    for k in range(dtc):
                        t3 = d[pdt + 4 * (tb + k):pdt + 4 * (tb + k) + 3]
                        tris.append(tuple(pv[j] if j < vc else dverts[vb + j - vc] for j in t3))
                self.dtri.append(tris)
                nb = []
                for j in range(vc):
                    a, b = pv[j], pv[(j + 1) % vc]
                    n = ns[j]
                    if n == 0:
                        continue
                    if n & DT_EXT_LINK:
                        ext.append((n & 0xff, base + i, a, b))
                    else:
                        nb.append((base + n - 1, a, b))
                self.adj.append(nb)
        self._link_ext(ext)
        self.n = len(self.verts)
        self.center = [tuple(sum(v[k] for v in pv) / len(pv) for k in range(3)) if pv else None for pv in self.verts]
        # Zusammenhangskomponenten; Hauptnetz = groesste (kleine Inseln: Daecher, Podeste)
        self.comp = [-1] * self.n
        sizes = []
        for i in range(self.n):
            if self.comp[i] >= 0 or not self.verts[i]:
                continue
            st, c = [i], len(sizes)
            self.comp[i] = c
            k = 0
            while st:
                u = st.pop()
                k += 1
                for v, _a, _b in self.adj[u]:
                    if self.comp[v] < 0:
                        self.comp[v] = c
                        st.append(v)
            sizes.append(k)
        self.main = max(range(len(sizes)), key=lambda c: sizes[c]) if sizes else -1

    # Kachelraender wie dtNavMesh::connectExtLinks: gegenueberliegende Seite, gleiche Randkoordinate, ueberlappend
    def _link_ext(self, ext):
        bykey = {}
        for side, poly, a, b in ext:
            ax = 0 if side in (0, 4) else 2          # Randachse: x fuer Seite 0/4, z fuer 2/6
            bykey.setdefault((side, round(a[ax], 2)), []).append((poly, a, b))
        for (side, c), lst in bykey.items():
            opp = bykey.get(((side + 4) & 7, c))
            if not opp:
                continue
            u = 2 if side in (0, 4) else 0            # Laufachse entlang des Randes
            for poly, a, b in lst:
                lo, hi = sorted((a[u], b[u]))
                for p2, a2, b2 in opp:
                    lo2, hi2 = sorted((a2[u], b2[u]))
                    s, e = max(lo, lo2), min(hi, hi2)
                    if e - s < 0.01:
                        continue
                    pa, pb = self._on_edge(a, b, u, s), self._on_edge(a, b, u, e)
                    qa, qb = self._on_edge(a2, b2, u, s), self._on_edge(a2, b2, u, e)
                    if abs(pa[1] - qa[1]) > CLIMB or abs(pb[1] - qb[1]) > CLIMB:
                        continue
                    # Portal in Kantenrichtung von a nach b (wie die innere Kante)
                    if (b[u] - a[u]) >= 0:
                        self.adj[poly].append((p2, pa, pb))
                    else:
                        self.adj[poly].append((p2, pb, pa))

    @staticmethod
    def _on_edge(a, b, u, t):
        d = b[u] - a[u]
        f = 0.0 if abs(d) < 1e-9 else (t - a[u]) / d
        return tuple(a[k] + (b[k] - a[k]) * f for k in range(3))

    # ---------- Punkt -> Polygon ----------
    @staticmethod
    def _inside(pv, x, z):
        c = False
        n = len(pv)
        for i in range(n):
            a, b = pv[i], pv[i - 1]
            if (a[2] > z) != (b[2] > z) and x < (b[0] - a[0]) * (z - a[2]) / (b[2] - a[2]) + a[0]:
                c = not c
        return c

    def height(self, poly, x, z):
        """Bodenhoehe im Polygon an (x, z): Detail-Dreiecke (genau), sonst Polygonflaeche."""
        for a, b, c in self.dtri[poly]:
            h = _tri_h(a, b, c, x, z)
            if h is not None:
                return h
        return self._height(self.verts[poly], x, z)

    @staticmethod
    def _height(pv, x, z):
        # Hoehe in der Polygonebene (Faecher-Dreiecke ab Ecke 0)
        for i in range(1, len(pv) - 1):
            a, b, c = pv[0], pv[i], pv[i + 1]
            den = (b[2] - c[2]) * (a[0] - c[0]) + (c[0] - b[0]) * (a[2] - c[2])
            if abs(den) < 1e-12:
                continue
            w1 = ((b[2] - c[2]) * (x - c[0]) + (c[0] - b[0]) * (z - c[2])) / den
            w2 = ((c[2] - a[2]) * (x - c[0]) + (a[0] - c[0]) * (z - c[2])) / den
            w3 = 1 - w1 - w2
            if min(w1, w2, w3) >= -1e-4:
                return w1 * a[1] + w2 * b[1] + w3 * c[1]
        return sum(v[1] for v in pv) / len(pv)

    def locate(self, p, max_dist=3.0, comp=None):
        """Netzpunkt p (x, y, z) -> (Polygon, Punkt auf dem Netz) oder (None, None); comp = nur diese Komponente."""
        x, y, z = p
        best = None
        for i, pv in enumerate(self.verts):
            if comp is not None and self.comp[i] != comp:
                continue
            if pv and self._inside(pv, x, z):
                h = self.height(i, x, z)
                d = abs(h - y)
                if best is None or d < best[0]:
                    best = (d, i, (x, h, z))
        if best and best[0] < 4.0:
            return best[1], best[2]
        # sonst naechste Kante
        best = None
        for i, pv in enumerate(self.verts):
            if comp is not None and self.comp[i] != comp:
                continue
            for j in range(len(pv)):
                a, b = pv[j], pv[(j + 1) % len(pv)]
                q = _closest_seg(a, b, p)
                d = math.dist(q, p)
                if best is None or d < best[0]:
                    best = (d, i, q)
        if best and best[0] <= max_dist:
            return best[1], best[2]
        return None, None

    # ---------- Wegsuche ----------
    def path(self, p0, p1, snap=5.0):
        """Netzpunkte -> geglaetteter Weg (Liste Netzpunkte) oder None, wenn nicht verbunden.
        Liegen die Punkte nicht im selben Teilnetz, rasten beide auf das Hauptnetz ein (hoechstens snap m)."""
        s, sp = self.locate(p0)
        e, ep = self.locate(p1)
        if s is None or e is None or self.comp[s] != self.comp[e]:
            s, sp = self.locate(p0, snap, self.main)
            e, ep = self.locate(p1, snap, self.main)
        if s is None or e is None:
            return None
        if s == e:
            return [sp, ep]
        # A* auf Polygonen, Position = Eintrittspunkt (Portalmitte)
        pos = {s: sp}
        g = {s: 0.0}
        came = {}
        openl = [(math.dist(sp, ep), s)]
        closed = set()
        while openl:
            _f, cur = heapq.heappop(openl)
            if cur == e:
                break
            if cur in closed:
                continue
            closed.add(cur)
            for nb, a, b in self.adj[cur]:
                if nb in closed:
                    continue
                mid = ((a[0] + b[0]) / 2, (a[1] + b[1]) / 2, (a[2] + b[2]) / 2)
                ng = g[cur] + math.dist(pos[cur], mid)
                if nb == e:
                    ng += math.dist(mid, ep)
                if ng < g.get(nb, 1e18):
                    g[nb] = ng
                    pos[nb] = mid
                    came[nb] = (cur, a, b)
                    heapq.heappush(openl, (ng + math.dist(mid, ep), nb))
        if e not in came:
            return None
        portals = []
        cur = e
        while cur != s:
            prv, a, b = came[cur]
            portals.append((a, b))
            cur = prv
        portals.reverse()
        return self._funnel(sp, ep, portals)

    @staticmethod
    def _funnel(sp, ep, portals):
        """Simple Stupid Funnel (Mononen) in x/z. Portal (a, b) = Kante des vorigen Polygons in dessen Umlaufsinn;
        Detour: links = b? -> wir bestimmen links/rechts ueber die Laufrichtung."""
        pts = [(sp, sp)]
        for a, b in portals:
            pts.append(_lr(a, b))
        pts.append((ep, ep))

        def area2(a, b, c):
            return (c[0] - a[0]) * (b[2] - a[2]) - (b[0] - a[0]) * (c[2] - a[2])

        out = [sp]
        apex, left, right = sp, pts[0][0], pts[0][1]
        ai = li = ri = 0
        i = 1
        while i < len(pts):
            pl, pr = pts[i]
            # rechts
            if area2(apex, right, pr) <= 0.0:
                if _eq(apex, right) or area2(apex, left, pr) > 0.0:
                    right, ri = pr, i
                else:
                    out.append(left)
                    apex, ai = left, li
                    left, right, li, ri = apex, apex, ai, ai
                    i = ai + 1
                    continue
            # links
            if area2(apex, left, pl) >= 0.0:
                if _eq(apex, left) or area2(apex, right, pl) < 0.0:
                    left, li = pl, i
                else:
                    out.append(right)
                    apex, ai = right, ri
                    left, right, li, ri = apex, apex, ai, ai
                    i = ai + 1
                    continue
            i += 1
        if not _eq(out[-1], ep):
            out.append(ep)
        return out


def _eq(a, b):
    return abs(a[0] - b[0]) < 1e-6 and abs(a[2] - b[2]) < 1e-6


def _lr(a, b):
    """Portal als (links, rechts) fuer den Trichter: Detour-Polygone laufen im Uhrzeigersinn (von oben, x rechts,
    z nach unten gesehen) - die gemeinsame Kante a->b des aktuellen Polygons: links = a, rechts = b."""
    return (a, b)


def _tri_h(a, b, c, x, z):
    den = (b[2] - c[2]) * (a[0] - c[0]) + (c[0] - b[0]) * (a[2] - c[2])
    if abs(den) < 1e-12:
        return None
    w1 = ((b[2] - c[2]) * (x - c[0]) + (c[0] - b[0]) * (z - c[2])) / den
    w2 = ((c[2] - a[2]) * (x - c[0]) + (a[0] - c[0]) * (z - c[2])) / den
    w3 = 1 - w1 - w2
    if min(w1, w2, w3) < -1e-4:
        return None
    return w1 * a[1] + w2 * b[1] + w3 * c[1]


def _closest_seg(a, b, p):
    d = [b[k] - a[k] for k in range(3)]
    L = sum(v * v for v in d)
    t = 0.0 if L < 1e-12 else max(0.0, min(1.0, sum((p[k] - a[k]) * d[k] for k in range(3)) / L))
    return tuple(a[k] + d[k] * t for k in range(3))
