"""Gemeinsame Kinder-Bewegungen (Storm Revolution data/rpg/1cmnbod1r.xfbin, Skelett 1cmnbod1) an eine Figur binden.

Stand-Demo-Figuren spielen nur Animationen ab, deren Clump die Figur selbst ist (sonst wird der Dummy-Koerper
1cmnbod1 gezeichnet - v22 „weisse Puppe“). Darum je Figur eine Kopie:
  - Clump/Modell/Material/Anm-Namen: 1cmn -> <code> (z. B. Clump c\\1nrt\\max\\1nrtbod1.max / 1nrtbod1)
  - Knochen/Modell/Material: umbenannt, wenn die Figur den Knochen hat (1nrt00t0 pelvis ...), sonst bleibt der Verweis auf das
    geladene gemeinsame Skelett 1cmnbod1 (fremde Kleidungsknochen) -> jeder Verweis bleibt aufloesbar.
"""
from xfbin_lib import Xfbin

COORD = "nuccChunkCoord"


def retarget(src: bytes, code: str, kid_defs: set) -> bytes:
    x = Xfbin.parse(src)
    new_path = {}

    def path_idx(p):
        q = p.replace("1cmn", code)
        if q not in x.paths:
            x.paths.append(q)
        return x.paths.index(q)

    def name_idx(n):
        q = n.replace("1cmn", code)
        if q not in x.names:
            x.names.append(q)
        return x.names.index(q)
    maps = []
    for t, p, n in x.maps:
        tn, pn, nn = x.types[t], x.paths[p], x.names[n]
        if "1cmn" not in pn + nn or tn in ("nuccChunkNull", "nuccChunkPage", "nuccChunkIndex"):
            maps.append((t, p, n))
            continue
        cand = (tn, pn.replace("1cmn", code), nn.replace("1cmn", code))
        if tn != "nuccChunkAnm" and cand not in kid_defs:
            maps.append((t, p, n))  # fehlt der Figur (fremde Kleidung, Material) -> weiter gemeinsames Skelett
        else:
            maps.append((t, path_idx(pn), name_idx(nn)))
    x.maps = maps
    out = x.serialize()
    assert Xfbin.parse(out).serialize() == out
    return out


def check(out: bytes, code: str, kid_defs: set, cmn_defs: set):
    """Jeder Verweis aufloesbar, Clump ist die Figur."""
    y = Xfbin.parse(out)
    refs = {r for pg in y.pages for r in y.page_refs(pg)
            if r[0] in (COORD, "nuccChunkClump", "nuccChunkModel", "nuccChunkMaterial")}
    miss = refs - kid_defs - cmn_defs
    clumps = {r[2] for r in refs if r[0] == "nuccChunkClump"}
    assert not miss and clumps == {code + "bod1"}, (code, sorted(miss)[:5], clumps)
    return len(refs & kid_defs), len(refs)
