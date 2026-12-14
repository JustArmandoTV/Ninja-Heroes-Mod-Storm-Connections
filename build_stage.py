"""Ninja Heroes – Schritt 1: Storm-4-Abenteuer-Hintergrund nach Connections bauen.

Erzeugt in ninja_heroes/build/:
  data/stage/modesel_nsa.xfbin          Connections-Stage + Storm-4-Seiten fuer modesel_adv00 (Modelle, Anm, Partikel, Texturen)
  data/stage/StageInfo.bin.xfbin        + neuer Eintrag STAGE_MODESEL_ADV (Kopie des Storm-4-Eintrags, Datei -> modesel_nsa)
  data/ui/max/modesel/modesel00_r01.xfbin  + Kamera/Licht/Naruto-Animation modesel_adv00_{ent,in,loop,out}00

Quellen werden immer frisch aus den Original-Archiven gelesen (bei Connections aus *.orig, falls schon gepatcht).
Nutzung: python build_stage.py
"""
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "tools"))
sys.path.insert(0, r"C:\Users\DEIN_NAME\Desktop\Naruto Storm Impact\tools")

from cpk_build import CpkBuilder  # noqa: E402  (nur zum Lesen)
from xfbin_dump import parse as xparse, replace_binary  # noqa: E402
from xfbin_lib import Xfbin  # noqa: E402

CONN = r"D:\SteamLibrary\steamapps\common\NARUTO X BORUTO Ultimate Ninja STORM CONNECTIONS\data\launch"
S4 = r"C:\Program Files (x86)\Steam\steamapps\common\NARUTO SHIPPUDEN Ultimate Ninja STORM 4\data"
OUT = os.path.join(HERE, "build")

STAGE_FILE = "data/stage/modesel_nsa.xfbin"
STAGEINFO = "data/stage/StageInfo.bin.xfbin"
R01 = "data/ui/max/modesel/modesel00_r01.xfbin"
NEW_STAGE = "STAGE_MODESEL_ADV"
SKIP = ("nuccChunkNull", "nuccChunkPage", "nuccChunkIndex")


def read_cpk(cpk, path):
    src = cpk + ".orig" if os.path.exists(cpk + ".orig") else cpk
    b = CpkBuilder(src)
    try:
        return b.get(path)
    finally:
        b.close()


def closure(src: Xfbin, start_pred, have: dict):
    """Seiten aus src, die start_pred erfuellen, plus alle Seiten, deren Chunks sie brauchen.
    Seiten, deren Chunks im Ziel (have) schon alle vorhanden sind, werden weggelassen."""
    defs = src.defining_page()
    need, seen = [], set()
    todo = [pg for pg in src.pages if start_pred(pg)]
    while todo:
        pg = todo.pop(0)
        if id(pg) in seen:
            continue
        seen.add(id(pg))
        own = [c[:3] for c in pg["chunks"] if c[0] not in SKIP]
        if own and all(c in have for c in own):
            continue  # schon im Ziel vorhanden
        clash = [c for c in own if c in have]
        if clash:
            raise RuntimeError(f"Teilweise Kollision: {clash[:5]}")
        need.append(pg)
        for r in src.page_refs(pg):
            if r[0] not in SKIP and r in defs and id(defs[r]) not in seen:
                todo.append(defs[r])
    return need


def merge(dst_bytes, src_bytes, start_pred):
    dst, src = Xfbin.parse(dst_bytes), Xfbin.parse(src_bytes)
    pages = closure(src, start_pred, dst.defining_page())
    for pg in pages:
        dst.append_page_from(src, pg)
    out = dst.serialize()
    # Kontrolle: neu einlesen, alle uebernommenen Chunks muessen aufloesbar sein
    chk = Xfbin.parse(out)
    defs = chk.defining_page()
    for pg in pages:
        for c in pg["chunks"]:
            if c[0] not in SKIP:
                assert c[:3] in defs, c[:3]
    return out, pages


# ---------------- StageInfo ----------------
ENTRY = 0x130
REC = 0xB0
ENTRY_PTRS = (0x00, 0x08, 0x10, 0x20, 0x30)
REC_PTRS = (0x00, 0x08, 0x10, 0x18, 0x38, 0x40, 0x50, 0x60, 0x78, 0x88, 0x90, 0xA0)


def q(d, o):
    return struct.unpack_from("<q", d, o)[0]


def cstr(d, o):
    return d[o:d.index(b"\0", o)]


def find_entry(d, name):
    n = struct.unpack_from("<I", d, 4)[0]
    for i in range(n):
        e = 0x10 + i * ENTRY
        if cstr(d, e + q(d, e)) == name:
            return e
    raise KeyError(name)


def add_stage(si: bytes, s4si: bytes, new_name: bytes, stage_file: bytes) -> bytes:
    d = bytearray(si)
    ver, n = struct.unpack_from("<II", d, 0)
    assert ver == 1010 and q(d, 8) == 8
    end = 0x10 + n * ENTRY
    if any(cstr(d, 0x10 + i * ENTRY + q(d, 0x10 + i * ENTRY)) == new_name for i in range(n)):
        raise RuntimeError("Eintrag existiert schon")
    # Sicherheitspruefung: kein Zeiger im Datenteil darf in den Eintragsbereich zeigen
    for o in range(end, len(d) - 7, 8):
        v = q(d, o)
        if v < 0 and 0x10 <= o + v < end:
            raise RuntimeError(f"Rueckwaerts-Zeiger bei {o:#x}")
    # Zeiger der alten Eintraege zeigen hinter die Einfuegestelle -> +ENTRY
    for i in range(n):
        e = 0x10 + i * ENTRY
        for f in ENTRY_PTRS:
            v = q(d, e + f)
            if v:
                assert e + f + v >= end, (hex(e), f)
                struct.pack_into("<q", d, e + f, v + ENTRY)
    # Quelle: Storm-4-Eintrag
    s = s4si
    se = find_entry(s, b"STAGE_MODESEL_ADV")
    entry = bytearray(s[se:se + ENTRY])
    nfiles, nrec = q(s, se + 0x18), q(s, se + 0x28)
    flist = se + 0x20 + q(s, se + 0x20)
    rlist = se + 0x30 + q(s, se + 0x30)
    assert nfiles == 1 and rlist == flist + 8, (nfiles, hex(flist), hex(rlist))

    # neuer Datenblock am Dateiende (nach Einfuegen verschiebt sich alles um ENTRY)
    d[end:end] = bytes(ENTRY)
    new_e = end
    base = (len(d) + 15) & ~15
    d += bytes(base - len(d))
    blob = bytearray()
    fixups = []  # (feldposition absolut, ziel-offset in blob)

    def put(b):
        off = len(blob)
        blob.extend(b + b"\0")
        while len(blob) % 8:
            blob.append(0)
        return off

    # Datei-Liste + Objekt-Eintraege direkt hintereinander (wie im Original)
    flist_off = len(blob)
    blob.extend(bytes(8))
    rec_off = len(blob)
    for r in range(nrec):
        blob.extend(s[rlist + r * REC:rlist + (r + 1) * REC])
    for r in range(nrec):
        rs = rlist + r * REC
        for f in REC_PTRS:
            v = q(s, rs + f)
            if not v:
                continue
            txt = cstr(s, rs + f + v)
            if f == 0:
                assert txt.startswith(b"data/stage/"), txt
                txt = stage_file
            fixups.append((base + rec_off + r * REC + f, put(txt)))
    fixups.append((base + flist_off, put(stage_file)))
    # Eintrags-Strings
    name_off = put(new_name)
    img_off = put(cstr(s, se + 0x08 + q(s, se + 0x08)))
    empty_off = put(cstr(s, se + 0x10 + q(s, se + 0x10)))
    d += blob
    for pos, tgt in fixups:
        struct.pack_into("<q", d, pos, base + tgt - pos)
    for f, tgt in ((0x00, name_off), (0x08, img_off), (0x10, empty_off), (0x20, flist_off), (0x30, rec_off)):
        struct.pack_into("<q", entry, f, base + tgt - (new_e + f))
    d[new_e:new_e + ENTRY] = entry
    struct.pack_into("<I", d, 4, n + 1)
    return bytes(d)


def stageinfo_payload(xfbin: bytes) -> bytes:
    for t, _p, name, body, _o in xparse(xfbin):
        if t == "nuccChunkBinary":
            return body[4:4 + struct.unpack(">I", body[:4])[0]]
    raise KeyError("binary")


def write(rel, data):
    p = os.path.join(OUT, rel)
    os.makedirs(os.path.dirname(p), exist_ok=True)
    with open(p, "wb") as f:
        f.write(data)
    print(f"  -> {rel} ({len(data):,} Bytes)")


def main():
    print("Lese Quellen ...")
    c_stage = read_cpk(os.path.join(CONN, "data1.cpk"), STAGE_FILE)
    c_si = read_cpk(os.path.join(CONN, "data1.cpk"), STAGEINFO)
    c_r01 = read_cpk(os.path.join(CONN, "data3.cpk"), R01)
    s_stage = read_cpk(os.path.join(S4, r"patch\12\data.cpk"), "data/stage/modesel00_stage.xfbin")
    s_si = read_cpk(os.path.join(S4, r"patch\12\data.cpk"), "data/stage/WIN64/StageInfo.bin.xfbin")
    s_r00 = read_cpk(os.path.join(S4, r"patch\12\launch.cpk"), "data/ui/max/modesel/modesel00_r00.xfbin")

    print("Stage zusammenfuehren ...")
    stage, pages = merge(c_stage, s_stage,
                         lambda pg: any("modesel_adv00" in c[1] for c in pg["chunks"]))
    print(f"  {len(pages)} Seiten uebernommen")
    write(STAGE_FILE, stage)

    print("Kamera/Naruto-Animation zusammenfuehren ...")
    r01, pages = merge(c_r01, s_r00, lambda pg: any("modesel_adv00" in c[1] for c in pg["chunks"]))
    print(f"  {len(pages)} Seiten uebernommen:", sorted({c[1] for pg in pages for c in pg['chunks'] if c[0] not in SKIP}))
    write(R01, r01)

    print("StageInfo ergaenzen ...")
    new_payload = add_stage(stageinfo_payload(c_si), stageinfo_payload(s_si),
                            NEW_STAGE.encode(), STAGE_FILE.encode())
    write(STAGEINFO, replace_binary(c_si, "stageInfo", new_payload))


if __name__ == "__main__":
    main()
