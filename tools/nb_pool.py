"""v61: Pool der zufaelligen Ninja-Battle-Herausforderer (Nutzerwunsch nach Test v58, Auswahl "Alle").

Figur kommt in den Pool, wenn
  - Connections sie spielbar fuehrt (data/spc/playerSettingParam.bin.xfbin hat <code>00) und eine Figur-ID hat
    (data/spc/characode.bin.xfbin, 1-basiert),
  - Connections ein Modell data/spc/<code>bod1.xfbin hat,
  - Revolution (data.cpk) eine Steh-Animation data/rpg/<code>bod1r.xfbin mit <code>nut0 hat und
  - jeder Verweis der Steh-Animation im Modell (oder in data/spc/<code>acc*.xfbin, wird dann mitgeladen) steht
    (kid_motion.check; Zubehoer-Clumps wie Faecher/Schwerter erlaubt, wenn die Zubehoer-Datei sie definiert).
Name = erster Text-Schluessel des <code>00-Eintrags (z. B. c_cha_333 -> "Kakashi Hatake"), deutsch aus
dataRegion.cpk data/message/WIN64/ger/messageInfo.bin.xfbin.
"""
import os
import re
import struct
import sys

HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path[:0] = [os.path.join(HERE, "tools"), r"C:\Users\DEIN_NAME\Desktop\Naruto Storm Impact\tools"]
from cpk_build import CpkBuilder  # noqa: E402
from xfbin_lib import Xfbin  # noqa: E402
import kid_motion  # noqa: E402

CO = r"D:\SteamLibrary\steamapps\common\NARUTO X BORUTO Ultimate Ninja STORM CONNECTIONS\data"
REV_DATA = r"C:\Program Files (x86)\Steam\steamapps\common\NARUTO SHIPPUDEN ULTIMATE NINJA STORM REVOLUTION\data\sim\data.cpk"
NB_ANM_WANT = ("nut0", "jmp0", "jmp1", "lan0", "lan1")  # Stehen + (Schritt 2) Springen/Landen
# v65 (Nutzer: Sprung aus Storm 4): Springen/Landen aus der Storm-4-Kampfdatei data/spc/<code>bod1c.xfbin
# (Connections-Figuren ohne Storm-4-Datei: Connections' gleiche Kampfdatei) -> v66 mit in data/rpg/<code>bod1r.xfbin
S4_DATA1 = r"C:\Program Files (x86)\Steam\steamapps\common\NARUTO SHIPPUDEN Ultimate Ninja STORM 4\data\launch\data1.cpk"
NB_JUMP = ("jmp0", "jmp1", "lan0")


def crc(k):
    c = 0xffffffff
    for ch in k.encode():
        c ^= ch << 24
        for _ in range(8):
            c = ((c << 1) ^ 0x04c11db7) & 0xffffffff if c & 0x80000000 else (c << 1) & 0xffffffff
    return c ^ 0xffffffff


def messages():
    p = os.path.join(CO, "launch", "dataRegion.cpk")
    b = CpkBuilder(p + ".orig" if os.path.exists(p + ".orig") else p)
    d = b.get("data/message/WIN64/ger/messageInfo.bin.xfbin")
    b.close()
    B = 0x11c  # Eintraege (48 Byte, Schluessel-CRC +0, Text +24) wie scratchpad cmsg / NOTIZEN v44
    ver, cnt = struct.unpack_from("<II", d, B)
    assert 0 < cnt < 200000, (ver, cnt)

    def sp(p):
        r = struct.unpack_from("<q", d, p)[0]
        if r == 0 or p + r < 0 or p + r >= len(d):
            return ""
        return d[p + r:d.index(b"\0", p + r)].decode("utf-8", "replace")
    return {struct.unpack_from("<I", d, B + 16 + 48 * i)[0]: sp(B + 16 + 48 * i + 24) for i in range(cnt)}


def characode(cb):
    d = cb.get("data/spc/characode.bin.xfbin")
    st = d.find(b"1nrt") - 45 * 8  # 1nrt = 46 (wie NH_KID_CODES)
    ids, k = {}, 0
    # v74: Eintraege wie "3mdr_2" (Test v73b: Tabelle endete dort -> Boruto-Aera ohne ID) - ganze Tabelle lesen
    while re.fullmatch(rb"[0-9a-z_]{4,7}\x00+", d[st + 8 * k:st + 8 * k + 8]):
        e = d[st + 8 * k:st + 8 * k + 8].split(b"\0")[0].decode()
        if len(e) == 4:
            ids[e] = k + 1
        k += 1
    assert ids.get("2kks") == 18 and ids.get("1nrt") == 46, ids
    return ids


def player_names(cb, msg):
    d = cb.get("data/spc/playerSettingParam.bin.xfbin")
    strs = [m.group().decode() for m in re.finditer(rb"[\x20-\x7e]{4,}", d)]
    out = {}
    for i, s in enumerate(strs):
        if re.fullmatch(r"[0-9a-z]{4}00", s) and s[:4] not in out and i + 1 < len(strs):
            out[s[:4]] = msg.get(crc(strs[i + 1]))
    assert out.get("2kks") == "Kakashi Hatake", out.get("2kks")
    return out


def rev_names(cpk):
    from cpk_list import read_utf
    with open(cpk, "rb") as f:
        f.read(16); hdr = read_utf(f.read(0x7F0))[0]
        f.seek(hdr["TocOffset"]); f.read(16); rows = read_utf(f.read(hdr["TocSize"]))
    return {((r.get("DirName") or "") + "/" + r["FileName"]).lstrip("/") for r in rows}


def build():
    """-> (pool [(code, id, name, extra_files, anms)], files {pfad: bytes} der Steh-Animationen, ausgelassen [(code, grund)])"""
    cb = CpkBuilder(os.path.join(CO, "launch", "data1.cpk.orig"))
    ids = characode(cb)
    names = player_names(cb, messages())
    spc = sorted(k for k in cb.by_path if k.startswith("data/spc/") and k.endswith(".xfbin"))
    cands = sorted(c for c in names if c in ids and names[c] and f"data/spc/{c}bod1.xfbin" in cb.by_path)
    have = rev_names(REV_DATA)
    cands = [c for c in cands if f"data/rpg/{c}bod1r.xfbin" in have]
    from rev_cpk import extract_bytes
    rev = extract_bytes(REV_DATA, [f"data/rpg/{c}bod1r.xfbin" for c in cands])
    pool, files, skipped = [], {}, []
    s4 = CpkBuilder(S4_DATA1)
    s4sim = CpkBuilder(os.path.join(os.path.dirname(os.path.dirname(S4_DATA1)), "sim", "data2.cpk"))  # v67
    s4p12 = CpkBuilder(os.path.join(os.path.dirname(os.path.dirname(S4_DATA1)), "patch", "12", "data.cpk"))
    src_of = {}
    for c in cands:
        src = rev[f"data/rpg/{c}bod1r.xfbin"]
        x = Xfbin.parse(src)
        an = {ch[2] for pg in x.pages for ch in pg["chunks"] if ch[0] == "nuccChunkAnm"}
        if c + "nut0" not in an:
            skipped.append((c, "kein %snut0" % c)); continue
        base = set(Xfbin.parse(cb.get(f"data/spc/{c}bod1.xfbin")).defining_page())
        sub = kid_motion.subset(src, {c + "nut0"})
        y = Xfbin.parse(sub)
        refs = {r for pg in y.pages for r in y.page_refs(pg)
                if r[0] not in kid_motion.KEEP_TYPES and r[0] != "nuccChunkAnm"}
        defs, extra = set(base), []
        for k in spc:
            if os.path.basename(k).startswith(c + "acc") and refs - defs:
                dd = set(Xfbin.parse(cb.get(k)).defining_page())
                if dd & (refs - defs):
                    extra.append(k); defs |= dd
        if not check_ok(sub, c, defs):
            skipped.append((c, "Stehen nicht aufloesbar")); continue
        anms = {c + "nut0"}
        # v67 (Test v66: Kampf-Sprung = falsche Bewegung): zuerst Storm 4 ABENTEUER (sim/data2.cpk bzw. patch/12
        # data/rpg/<code>bod1r.xfbin: jmp0/jmp1/lan0 des Freilaufs), sonst Storm-4-Kampf (bod1c), sonst Connections.
        # v66: Seiten in DIESELBE Datei wie das Stehen (getrennte Datei wurde nicht abgespielt).
        af = f"data/rpg/{c}bod1r.xfbin"
        jf = f"data/spc/{c}bod1c.xfbin"
        for tag, arc, fn in (("S4-Abenteuer", s4p12, af), ("S4-Abenteuer", s4sim, af), ("S4-Kampf", s4, jf), ("Connections", cb, jf)):
            if fn not in arc.by_path:
                continue
            try:
                jsrc = arc.get(fn)
                xj = Xfbin.parse(jsrc)
                anj = {ch[2] for pg in xj.pages for ch in pg["chunks"] if ch[0] == "nuccChunkAnm"}
                want = {c + s for s in NB_JUMP if c + s in anj}
                if want != {c + s for s in NB_JUMP}:
                    continue
                subj = kid_motion.subset(jsrc, want)
                y = Xfbin.parse(sub)
                xj = Xfbin.parse(subj)
                for pg in xj.pages[1:]:
                    y.append_page_from(xj, pg)
                merged = y.serialize()
                assert Xfbin.parse(merged).serialize() == merged
                yan = {ch[2] for pg in Xfbin.parse(merged).pages for ch in pg["chunks"] if ch[0] == "nuccChunkAnm"}
                if want <= yan and check_ok(merged, c, defs):
                    sub = merged
                    anms |= want
                    src_of[c] = tag
                    break
            except Exception as e:  # z. B. 3hsm: Datei nicht lesbar -> naechste Quelle
                skipped.append((c, tag + " Sprung: " + str(e)[:60]))
        pool.append((c, ids[c], names[c], extra, sorted(anms)))
        files[f"data/rpg/{c}bod1r.xfbin"] = sub
    cb.close()
    s4.close()
    s4sim.close()
    s4p12.close()
    import collections
    print("  Sprung-Animationen:", dict(collections.Counter(src_of.values())))
    return pool, files, skipped


def check_ok(sub, c, defs):
    try:
        kid_motion.check(sub, c, defs)
        return True
    except AssertionError as e:
        a = e.args[0] if e.args else None
        # Zubehoer-Clump (Faecher, Schwert ...): nichts fehlt, nur weitere Clumps aus der Zubehoer-Datei
        return (isinstance(a, tuple) and len(a) == 3 and a[1] == [] and
                all(cl == c + "bod1" or any(cl == r[2] for r in defs if r[0] == "nuccChunkClump") for cl in a[2]))


def c_str(s):
    out = '"'
    for b in s.encode("utf-8"):
        out += chr(b) if 32 <= b < 127 and chr(b) not in '"\\?' else "\\%03o" % b
    return out + '"'


def header(pool):
    lines = ["/* v61: zufaellige Ninja-Battle-Herausforderer - erzeugt von build_hub.py (tools/nb_pool.py), nicht von Hand */",
             "#define NB_POOL_N %d" % len(pool),
             "/* jump: Bit 0 jmp0 (Absprung), 1 jmp1 (Flug), 2 lan0 (Landung) - v65 aus Storm 4, v66 in <code>bod1r.xfbin */",
             "static const struct { int id; const char *code; const char *name; const char *extra; int jump; } nb_pool[NB_POOL_N] = {"]
    for c, i, n, extra, anms in pool:
        assert len(extra) <= 1, (c, extra)
        jump = sum(1 << k for k, s in enumerate(NB_ANM_WANT[1:]) if c + s in anms)
        lines.append("    {%d, \"%s\", %s, %s, %d}," % (i, c, c_str(n), ('"%s"' % extra[0]) if extra else "NULL", jump))
    lines.append("};")
    return ("\n".join(lines) + "\n").encode("ascii")
