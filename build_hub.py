"""Baut die Ninja-Heroes-Hub-Szenen als native Stand-Demos (Durchstich: Kinder-Figur auf dem Trainingsplatz SI00A).

Je Figur (1nrt, 1skr, 1ssk – nur diese Kinder haben native Steh-Animationen) eine Szene „nh_hub_<code>“:
  - data/rpg/staParam.xfbin            (launch/data1.cpk): Szenen-Verzeichnis, Eintrag -> Skriptnamen (Pfad nur fuer den Namen)
  - data/adv/param/advStaStageParam.bin.xfbin (data1.cpk): Szene -> Stage STAGE_SI00A
  - data/sta/sta_script.xfbin          (sim/data2.cpk):    Lua-5.1-Bytecode „nh_hub_<code>“ + „nh_hub_<code>_l“
Neue Eintraege werden hinten angehaengt; vorhandene selbst-relative Zeiger verschieben sich um die Eintragsgroesse
(Prueffall: ohne neue Eintraege kommt jede Datei byte-gleich heraus).
Ausgabe: build/data/...
"""
import math
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "tools"))
sys.path.insert(0, r"C:\Users\DEIN_NAME\Desktop\Naruto Storm Impact\tools")
from cpk_build import CpkBuilder  # noqa: E402
from xfbin_lib import Xfbin  # noqa: E402
import luagen  # noqa: E402
from luagen import Script  # noqa: E402

DATA = r"D:\SteamLibrary\steamapps\common\NARUTO X BORUTO Ultimate Ninja STORM CONNECTIONS\data"
SRC = {
    "data/rpg/staParam.xfbin": "launch/data1.cpk",
    "data/adv/param/advStaStageParam.bin.xfbin": "launch/data1.cpk",
    "data/sta/sta_script.xfbin": "sim/data2.cpk",
    "data/stage/AdvStageInfo.bin.xfbin": "launch/data1.cpk",
}
# Alle Kinder (Seite 5 ohne Haku/Zabuza). Animationen aus der Kampf-Datei <code>bod1c.xfbin: <code>nut0 (stehen),
# <code>run1 (rennen) - fuer alle 15 geprueft. Die DLL schaltet beim Laufen zwischen beiden um.
KIDS = ["1nrt", "1ssk", "1skr", "1sik", "1tyo", "1ino", "1nej", "1roc", "1ten", "1kib", "1sin", "1hnt", "1gar",
        "1knk", "1tmr"]
# Storm-4-Konoha (Hauptspiel, ADV_konohagakure) KOMPLETT wie im Storm-4-Abenteuer: Gebiete 01-05 (Tor -> Hauptstrasse
# -> Fluss -> Platz -> Einkaufsstrasse -> Hokage-Residenz mit Hokage-Felsen) + Himmel. Storm 4 laedt in Konoha immer alle
# fuenf Gebiete (advStageAreaParam: jedes Gebiet hat die vier anderen als Nachbarn). Die Eintraege stehen noch in
# Connections' AdvStageInfo, nur die Dateien fehlen -> eigenes Patch-Archiv data/patch/171/common.cpk.
# WICHTIG (Analyse v19-Test): Eine Stand-Demo zeigt immer nur die AKTIVE Stage. ccStartStandDemoMode (0x572780)
# aktiviert von selbst nur die ERSTE Stage aus advStaStageParam (ccChangeStage 0x5c4bc0 mit Schalter 0) - weitere
# Stages werden nur geladen. Native Abenteuer-Szenen rufen deshalb gleich nach dem Start
# ccChangeStage(CCD_STAGE_..., false, 1, true) auf (Kennung = CRC32 des Stage-Namens, siehe stage_id()).
# -> EIN Sammel-Eintrag mit allen Objekten von Gebiet 01-05 + Himmel (47; Kampf-Stages haben bis 146, gleicher
# Aufbau-Code 0xa84030/0xa7fc30), Dateiliste/Einstellungen von AREA01, aktiviert wie nativ.
ADV_NEW = [("STAGE_SA70A_AREA90", "STAGE_SA70A_AREA01",
            ["STAGE_SA70A_AREA01", "STAGE_SA70A_AREA02", "STAGE_SA70A_AREA03", "STAGE_SA70A_AREA04",
             "STAGE_SA70A_AREA05", "STAGE_SA70Z_SKY01"])]
ADV_EXCLUDE = set()  # Objekte (Feld 0x08), die nicht uebernommen werden
# Name: Platzhalter-Haeuser (0x1df5c0) schneiden vom Platzhalternamen so viele Zeichen ab, wie das Stage-Kuerzel
# (Name ohne "STAGE_", klein) lang ist -> muss wie "sa70a_area03" 12 Zeichen haben, sonst kaputte Hausnamen
STAGES = ["STAGE_SA70A_AREA90"]
# v49: Bandai-Warenhaus (Storm 4 sa70g, Eingang in Gebiet 04) als eigene Szene je Kind/Kostuem "nh_shop_<code>[_k]".
# Eigener Sammel-Eintrag wie Konoha: Dateien/Objekte von STAGE_SA70G, aber ohne Nachbar-Liste (STAGE_SA70G nennt
# Gebiet 04 als Nachbarn). Name 12 Zeichen nach "STAGE_" wie die Konoha-Eintraege.
SHOP_STAGE_NEW = ("STAGE_SA70G_AREA90", "STAGE_SA70G", ["STAGE_SA70G"])
SHOP_STAGES = ["STAGE_SA70G_AREA90"]
ADV_NEW = ADV_NEW + [SHOP_STAGE_NEW]
# Testschalter: NH_TEST=QUELLE1,QUELLE2,... baut STAGE_SA70A_AREA90 nur aus diesen Quell-Eintraegen
# (z. B. NH_TEST=STAGE_SA70A_AREA01,STAGE_SA70A_AREA01_build01,STAGE_SA70A_AREA01_plant).
_TEST = [s for s in os.environ.get("NH_TEST", "").split(",") if s]
if _TEST:
    ADV_NEW = [("STAGE_SA70A_AREA90", _TEST[0], _TEST), SHOP_STAGE_NEW]
NUL_BYTE = bytes(1)


def _crc_table():
    t = []
    for i in range(256):
        c = i << 24
        for _ in range(8):
            c = ((c << 1) ^ 0x04C11DB7) if c & 0x80000000 else (c << 1)
        t.append(c & 0xFFFFFFFF)
    return t


_CRC = _crc_table()


def stage_id(name):
    """Stage-Kennung wie im Spiel (0x127c020: CRC32 MSB-first, Start/Ende invertiert) = Wert von CCD_STAGE_<..>."""
    c = 0xFFFFFFFF
    for b in name.encode("ascii"):
        c = ((c << 8) & 0xFFFFFFFF) ^ _CRC[(b ^ (c >> 24)) & 0xFF]
    return (~c) & 0xFFFFFFFF


# Gegenprobe mit den Konstanten aus der EXE (0xabf050: CCD_STAGE_SA82A_AREA01 = 1393435139.0 usw.)
assert stage_id("STAGE_SA82A_AREA01") == 1393435139 and stage_id("STAGE_SA85C") == 3523486168
assert stage_id("STAGE_SA82B_AREA01") == 3219933021
STAGE_ID = stage_id("STAGE_SA70A_AREA90")
S4 = r"C:\Program Files (x86)\Steam\steamapps\common\NARUTO SHIPPUDEN Ultimate Ninja STORM 4\data"
S4_STAGE_FILES = ["data/stage/sa70a.xfbin", "data/stage/sa70z.xfbin", "data/stage/sa70h.xfbin", "data/stage/sa70i.xfbin",
                  "data/stage/sa70g.xfbin"]  # v49: Bandai-Warenhaus
# Bewegungen wie im Ninja-Welt-Turnier (Storm Revolution):
#  - Stehen: kindeigene Datei data/rpg/<code>bod1r.xfbin (Animation <code>nut0, direkt an die Figur gebunden)
#  - Rennen: Konohamaru (einzige Turnier-Figur in Kindergroesse) data/rpg/2knkbod1r.xfbin 2knkrun0, je Kind umgebunden
#    (tools/kid_motion.py) -> data/rpg/nh_<code>run.xfbin, Animation <code>nhrun0. Konohamarus Skelett
#    data/spc/2knkbod1.xfbin wird mit geladen (Verweise auf Modelle/Materialien/fremde Knochen bleiben dort).
#  (v22/v23 gemeinsame 1cmn-Bewegungen: weisse Puppe bzw. gestreckter Koerper ohne Kopf)
REV = r"C:\Program Files (x86)\Steam\steamapps\common\NARUTO SHIPPUDEN ULTIMATE NINJA STORM REVOLUTION\data\sim"
REV_RUN = "data/rpg/2knkbod1r.xfbin"
RUN_HELPER = "data/spc/2knkbod1.xfbin"
RUN_SLOW = 2.5  # Lauf-Zyklus 18 -> 45 Bilder (v46 Wunsch nach Test v45: Animation -20 %; v29-v45 2.0, v28 1.5)
EXTRA_LOAD = {"1tmr": ["data/spc/1tmracc1.xfbin"]}
# v54: Ninja Battles Schritt 1 - fester Test-Herausforderer Kakashi (2kks) in Konoha; die DLL legt ihn an (nb_spawn in
# dll/ninjaheroes.c, NB_FILE/NB_IDLE_FILE). Connections-Modell + Revolution-Animationen (Stehen 2kksnut0, fuer Schritt 2
# schon Springen/Landen); im Laden nicht geladen.
NB_CODE = "2kks"
NB_LOAD = ["data/spc/2kksbod1.xfbin", "data/rpg/2kksbod1r.xfbin"]  # v54-v60 fest; ab v61 Pool (tools/nb_pool.py)
# v56: Herausforderer leuchtet wie Storm-4-Kampf-Bewohner (3efadv_aura_v_eff00, violett; schwere spaeter aura_r) und traegt
# die gruene !-Sprechblase (adv_adv_talkicon_subevent00). Storm-4-Dateien unveraendert (Connections hat keine gleichnamigen);
# die DLL legt die Anm-Objekte an (nb_fx_* in dll/ninjaheroes.c), Verweise auf 1efcmn laedt das Skript ohnehin.
NB_FX_LOAD = {"data/ui/adv/adv_free_r00.xfbin": "REV", "data/effect/3efadv.xfbin": "data.cpk"}
NB_ICON_ANM = "adv_adv_talkicon_buddy00"  # v65 (Nutzer): Revolution-Sprechblase mit zwei Figuren statt Storm-4-!
NB_ICON_SLOW = 2  # v57 (Test v56: Blase huepft viel zu schnell - 20 Bilder je Huepfer laufen in Connections mit 60/s)


def nb_icon_buddy(d):
    """v66 (Test v65: Symbol wechselte, Handschlag/Tuer statt zwei Figuren): alle talkicon-Anms teilen den Atlas
    adv_talkicon (256 x 192, DXT5, 4 x 3 Felder zu 64 x 64) und schalten die Felder per Material-Animation -> jedes Feld
    wird zum Feld unten rechts (zwei Figuren). DXT5: 4x4-Bloecke zu 16 Byte, Zeile = 64 Bloecke."""
    sys.path.insert(0, r"C:\Users\DEIN_NAME\Desktop\NSUNS4 Engine\work")
    from xfbin_dump import parse
    from nut2png import nut_textures
    out = bytearray(d)
    for t, _path, name, body, pos in parse(d):
        if t == "nuccChunkTexture" and name == "adv_talkicon":
            fmt, w, h, data, off = next(nut_textures(body))
            assert (fmt, w, h, len(data)) == (2, 256, 192, 49152), (fmt, w, h, len(data))
            base = d.find(body, pos) + off
            assert d[base:base + len(data)] == data
            bw = w // 4
            def blk(bx, by):
                return base + (by * bw + bx) * 16
            for cy in range(3):
                for cx in range(4):
                    if (cx, cy) == (3, 2):
                        continue
                    for by in range(16):
                        for bx in range(16):
                            src = blk(48 + bx, 32 + by)
                            dst = blk(cx * 16 + bx, cy * 16 + by)
                            out[dst:dst + 16] = d[src:src + 16]
            return bytes(out)
    raise KeyError("adv_talkicon")


def nb_icon_slow(d, factor=NB_ICON_SLOW, anm=None):
    """Huepf-Animation der !-Blase verlangsamen: Laenge und alle Schluesselbild-Zeiten (Datensaetze zu 16 Byte
    {Zeit, 3 Werte}, Zeiten 0, 100, ... bis Laenge, Ende 0xffffffff) mal factor."""
    import struct
    x = Xfbin.parse(d)
    hit = [(pos, size) for pg in x.pages for t, p, na, pos, size in pg["chunks"] if t == "nuccChunkAnm" and na == (anm or NB_ICON_ANM)]
    assert len(hit) == 1, hit
    pos, size = hit[0]
    pos += 12  # Chunk-Kopf (Groesse, Index, Version)
    size -= 12
    out = bytearray(d)
    length, step = struct.unpack_from(">II", d, pos)
    assert (length, step) == (2000, 100), (length, step)
    runs = 0
    q = pos
    while q < pos + size - 16:
        if struct.unpack_from(">I", d, q)[0] == 0 and struct.unpack_from(">I", d, q + 16)[0] == step:
            k, t = q, 0
            while struct.unpack_from(">I", d, k)[0] == t and t <= length:
                k += 16; t += step
            if t == length + step and struct.unpack_from(">I", d, k)[0] == 0xffffffff:
                for r in range(q, k, 16):
                    struct.pack_into(">I", out, r, struct.unpack_from(">I", d, r)[0] * factor)
                runs += 1
                q = k
                continue
        q += 4
    assert runs >= 1, runs  # v65: Revolution-Blase 1 Spur, Storm 4 hatte 2
    struct.pack_into(">I", out, pos, length * factor)
    return bytes(out)


NB_ANMS = {"2kksnut0", "2kksjmp0", "2kksjmp1", "2kkslan0", "2kkslan1"}  # Temaris Steh-Animation braucht Faecher 1tmrfan2
# v46: Gehen (leichter Stick / Shift) wie im Ninja-Welt-Turnier: Gehen der Kinder-Grundfigur (Revolution
# data/rpg/1cmnbod1r.xfbin 1cmnwlk0_m, Maedchen 1cmnwlk0_f), je Kind wie das Rennen umgebunden -> data/rpg/nh_<code>wlk.xfbin
# (Animation <code>nhwlk0_m/_f). Die Quelle zeichnet nur '1cmn00t0 body' -> alle Kindmodelle werden eingetragen
# (kid_motion.add_models). Skelett data/spc/1cmnbod1.xfbin laedt das Hub-Skript ohnehin.
REV_WALK = "data/rpg/1cmnbod1r.xfbin"
WALK_HELPER = "data/spc/1cmnbod1.xfbin"
WALK_SLOW = 2.0  # wie das Rennen: Revolution-Bewegungen laufen in Connections sonst doppelt so schnell
GIRLS = {"1skr", "1ino", "1hnt", "1ten", "1tmr"}
# v48 Sprint (Test v47: "Sprint-Animation extrem schnell", Entscheidung "Anim 1/3, Tempo +30 %"): kindeigenes Duell-Rennen
# <code>run1 aus data/spc/<code>bod1c.xfbin (12-18 Bilder je Zyklus) 3x langsamer in eigener Datei
# data/rpg/nh_<code>spr.xfbin, Animation <code>nhspr0 (eindeutiger Name). Tempo in dll/ninjaheroes.c fl_sprint_speed.
SPRINT_SLOW = 3.0
# Figur-ID (characode, 1-basiert = PL_ID_<CODE>, EXE 0xac0fa4) wie NH_KID_CODES in dll/ninjaheroes.c
KID_IDS = {"1nrt": 46, "1ssk": 47, "1skr": 48, "1roc": 49, "1nej": 50, "1hnt": 51, "1gar": 52, "1ten": 97, "1ino": 98,
           "1sik": 99, "1tyo": 100, "1kib": 101, "1sin": 103, "1tmr": 104, "1knk": 105}
# v46 Kostueme: je Kostuem (BattleSelectParam +0xF4 = playerSettingParam-Kostuem) eine eigene Szene nh_hub_<code>_<k>.
# Die Figur entsteht dort wie in der nativen Vorlage ads_s010_sta_020 (ccCreateCast(PL_ID_1SSK, "1ssk", 3) + Laden von
# data/spc/1ssybod1.xfbin): ccCreateCast(ID, code, kostuem) -> EXE waehlt das Kostuem-Modell (duelPlayerParam
# <code>prm_bas) und spielt die Animationen der Grundfigur darauf ab.
COSTUMES = None  # [(code, kostuem, modell)] - kid_costumes()
# v74 (Test v73b: "Itachi freigeschaltet, aber nicht im Hub spielbar", Entscheidung Revolution-Animationen):
# erwachsene Pool-Figuren (tools/nb_pool.py) mit eigenen Revolution-Bewegungen (tools/adult_motion.py)
ADULTS = None  # {code: dict(id, extra, files, motion)} - adults()
ADULT_COSTUMES = None
ADULT_SKIP = []


def adults():
    """Pool-Figuren ausser den Kindern, deren Rennen/Gehen/Sprint sich bauen lassen (sonst ADULT_SKIP)."""
    global ADULTS
    if ADULTS is not None:
        return ADULTS
    import nb_pool
    import adult_motion
    from rev_cpk import extract_bytes
    pool, _files, _skip = nb_pool.build()
    cand = [(c, i, extra) for c, i, _n, extra, _a in pool if c not in KIDS]
    rev = extract_bytes(os.path.join(REV, "data.cpk"), [idle_file(c) for c, _i, _e in cand] + [REV_WALK])
    cb = CpkBuilder(os.path.join(DATA, "launch", "data1.cpk.orig"))
    cmn_skel = cb.get(WALK_HELPER)  # v78: Buergerlauf 1cmnrun0 (Revolution 1cmnbod1r.xfbin) fuer Figuren ohne run0
    # v79: Storm-4-Abenteuer-Gehen (1cmnwlk0_m/_f) + eigenes Storm-4-wlk0 der Figur (Storm 4 sim/data2.cpk)
    b4 = CpkBuilder(os.path.join(S4, "sim", "data2.cpk"))
    s4_cmn = b4.get(REV_WALK)
    s4_own = {c: b4.get(idle_file(c)) for c, _i, _e in cand if idle_file(c) in b4.by_path}
    b4.close()
    ADULTS = {}
    for c, i, extra in cand:
        defs = set(Xfbin.parse(cb.get(f"data/spc/{c}bod1.xfbin")).defining_page())
        for f in extra:
            defs |= set(Xfbin.parse(cb.get(f)).defining_page())
        try:
            cmn = dict(src=rev[REV_WALK], skel=cmn_skel, own_skel=cb.get(f"data/spc/{c}bod1.xfbin"), idle=rev[idle_file(c)],
                       s4src=s4_cmn)
            files, m = adult_motion.build(c, rev[idle_file(c)], cb.get(f"data/spc/{c}bod1c.xfbin"), defs, foot_speed, cmn,
                                          s4_own.get(c))
        except Exception as e:  # z. B. 2jug (Kurvenformat), 3hsm (Name nicht ASCII)
            files, m = None, "Fehler " + str(e)[:60]
        if not files:
            ADULT_SKIP.append((c, m))
            continue
        ADULTS[c] = dict(id=i, extra=list(extra), files=files, motion=m)
    cb.close()
    return ADULTS


def char_id(code):
    return KID_IDS[code] if code in KID_IDS else adults()[code]["id"]


def adult_costumes():
    """Kostueme > 0 der Erwachsenen wie kid_costumes(); Kostuem nur, wenn das Kostuem-Modell in Connections liegt."""
    global ADULT_COSTUMES
    if ADULT_COSTUMES is not None:
        return ADULT_COSTUMES
    ad = adults()
    ids = {v["id"]: k for k, v in ad.items()}
    b = CpkBuilder(os.path.join(DATA, "launch", "data1.cpk.orig"))
    ps, dp = b.get("data/spc/playerSettingParam.bin.xfbin"), b.get("data/spc/duelPlayerParam.xfbin")
    models = {}
    for na, body in _bin_payload(dp, "prm_bas"):
        if na[:4] in ad:
            models[na[:4]] = [body[8 * k:8 * k + 8].split(b"\0")[0].decode("ascii", "replace") for k in range(12)]
    (_na, body), = list(_bin_payload(ps, "playerSettingParam"))
    _ver, n = struct.unpack_from("<II", body, 0)
    out = set()
    for i in range(n):
        _sid, chara, costume = struct.unpack_from("<iii", body, 0x10 + 0x40 * i)
        code = ids.get(chara)
        if not code or costume <= 0 or code not in models:
            continue
        m = (models[code][costume + 1] if costume + 1 < 12 else "") or code
        if m == code or f"data/spc/{m}bod1.xfbin" in b.by_path:
            out.add((code, costume, m))
    b.close()
    ADULT_COSTUMES = sorted(out)
    return ADULT_COSTUMES


def all_costumes():
    return kid_costumes() + adult_costumes()


def walk_file(code):
    return "data/rpg/nh_%swlk.xfbin" % code


def walk_src(code):
    return "1cmnwlk0_f" if code in GIRLS else "1cmnwlk0_m"


def walk_anm(code):
    return walk_src(code).replace("1cmn", code + "nh")


def sprint_file(code):
    return "data/rpg/nh_%sspr.xfbin" % code


def sprint_anm(code):
    return code + "nhspr0"


def scene_name(code, costume=0):
    return f"nh_hub_{code}" + (f"_{costume}" if costume else "")


def shop_scene_name(code, costume=0):
    """v49: Bandai-Warenhaus - muss zu g_shop_demo_buf in dll/ninjaheroes.c passen"""
    return f"nh_shop_{code}" + (f"_{costume}" if costume else "")


def _bin_payload(d, name_end):
    x = Xfbin.parse(d)
    for pg in x.pages:
        for t, _pa, na, pos, size in pg["chunks"]:
            if t == "nuccChunkBinary" and na.endswith(name_end):
                yield na, d[pos + 12 + 4:pos + 12 + size]


def kid_costumes():
    """Kostueme > 0 der Kinder aus playerSettingParam (Eintraege 0x40 ab +0x10: +4 Figur, +8 Kostuem, +0x10 Name) und
    Modell je Kostuem aus duelPlayerParam <code>prm_bas (+8*(kostuem+1), leer = Grundmodell)."""
    global COSTUMES
    if COSTUMES is not None:
        return COSTUMES
    b = CpkBuilder(os.path.join(DATA, "launch", "data1.cpk.orig"))
    ps, dp = b.get("data/spc/playerSettingParam.bin.xfbin"), b.get("data/spc/duelPlayerParam.xfbin")
    b.close()
    models = {}
    for na, body in _bin_payload(dp, "prm_bas"):
        if na[:4] in KID_IDS:
            models[na[:4]] = [body[8 * k:8 * k + 8].split(b"\0")[0].decode("ascii") for k in range(12)]
    (_na, body), = list(_bin_payload(ps, "playerSettingParam"))
    ver, n = struct.unpack_from("<II", body, 0)
    ids = {v: k for k, v in KID_IDS.items()}
    out = set()
    for i in range(n):
        e = 0x10 + 0x40 * i
        _sid, chara, costume = struct.unpack_from("<iii", body, e)
        code = ids.get(chara)
        if code and costume > 0:
            m = models[code][costume + 1] if costume + 1 < 12 else ""
            out.add((code, costume, m or code))
    COSTUMES = sorted(out)
    assert all(models[c][0] == c and models[c][1] == c for c in KIDS), "duelPlayerParam: Grundmodell != Kuerzel"
    return COSTUMES


def foot_speed(data, anm, th=6.0, median=False):
    """Fussweg am Boden in cm je Bild (Mittel linker/rechter Fuss), wie scratchpad stride3.py / v28-Messung.
    v46 Gehen (median=True, th=2.5): beim Gehen liegt der Fuss lange tief, mit 6 cm Schwelle zaehlten Aufsetz-Bilder
    (Fuss schwingt noch nach vorn) mit -> Mittel 0.56 statt 1.2 cm/Bild; Median der Standbilder ist robust."""
    import mob_crowd
    A = mob_crowd.S4Anim(data, anm)
    vs = []
    for s in ("l foot", "r foot"):
        k = [n for n in A.cur if n.strip().endswith(s)]
        if not k:
            continue
        pts = [A.world(k[0], f)[0] for f in range(A.frames + 1)]
        zmin = min(p[2] for p in pts)
        st = [f for f in range(A.frames) if pts[f][2] < zmin + 6 and pts[f + 1][2] < zmin + 6]
        if st and median:
            d = sorted(pts[f + 1][1] - pts[f][1] for f in st)
            vs.append(d[len(d) // 2])
        elif st:
            vs.append(sum(pts[f + 1][1] - pts[f][1] for f in st) / len(st))
    return abs(sum(vs) / len(vs)) if vs else 0.0


def motion_header(motion):
    """dll/nh_motion_gen.h: Gehen/Sprint je Kind + Kostuem-Szenen."""
    L = ["/* GENERIERT von build_hub.py - nicht von Hand aendern.",
         "   Gehen: Revolution 1cmnwlk0 je Kind umgebunden (walk = Fussweg cm je Bild nach WALK_SLOW),",
         "   duel = Fussweg der Duell-Renn-Animation <code>run1 (data/spc/<code>bod1c.xfbin) in cm je Bild (Original-Takt),",
         "   spr = dieselbe Animation SPRINT_SLOW-fach verlangsamt (v48, eigene Datei, eigener Name).",
         "   Kostueme: Szene nh_hub_<code>_<kostuem> (ccCreateCast mit Kostuem, Modell aus duelPlayerParam). */",
         "#ifndef NH_MOTION_GEN_H", "#define NH_MOTION_GEN_H",
         "/* v74: Erwachsene mit eigenen Revolution-Bewegungen (tools/adult_motion.py), run = Fussweg des Rennens",
         "   <code>nhrun0 in cm je Bild (0 = Kinder-Tabelle in der DLL). */",
         "typedef struct { const char *code, *walk_anm, *walk_file; float walk, duel; const char *spr_anm, *spr_file; "
         "int spr_frames; float run; } NhMotion;",
         "static const NhMotion nh_motion[] = {"]
    for code in KIDS:
        m = motion[code]
        L.append('    {"%s", "%s", "%s", %.2ff, %.2ff, "%s", "%s", %d, 0.0f},' % (
            code, walk_anm(code), walk_file(code), m["walk"], m["duel"], sprint_anm(code), sprint_file(code), m["spr"]))
    for code, a in sorted(adults().items()):
        m = a["motion"]
        L.append('    {"%s", "%snhwlk0", "%s", %.2ff, %.2ff, "%s", "%s", %d, %.2ff},' % (
            code, code, walk_file(code), m["walk"], m["duel"], sprint_anm(code), sprint_file(code), m["spr"], m["run"]))
    L += ["};", "#define NH_MOTION_N ((int)(sizeof nh_motion / sizeof nh_motion[0]))",
          "/* v74: alle Figuren mit Hub-Szene (Kinder + Erwachsene); extra = Zubehoer-Datei (oder NULL) */",
          "typedef struct { int id; const char *code; } NhHubChar;",
          "static const NhHubChar nh_hub_chars[] = {"]
    L += ['    {%d, "%s"},' % (KID_IDS[c], c) for c in KIDS]
    L += ['    {%d, "%s"},' % (a["id"], c) for c, a in sorted(adults().items())]
    L += ["};", "#define NH_HUB_CHAR_N ((int)(sizeof nh_hub_chars / sizeof nh_hub_chars[0]))",
          "typedef struct { int chara, costume; const char *code, *model; } NhCostume;",
          "static const NhCostume nh_costume[] = {"]
    L += ['    {%d, %d, "%s", "%s"},' % (char_id(c), k, c, m) for c, k, m in all_costumes()] or ['    {0, 0, "", ""},']
    L += ["};", "#define NH_COSTUME_N %d" % len(all_costumes()), "#endif", ""]
    return "\n".join(L)


# NPCs: Storm-4-Konoha-Platzierungen (sa70a_area01-05) als Anm-Objekte, siehe tools/mob_crowd.py
NH_NO_MOB = os.environ.get("NH_NO_MOB") == "1"  # Testschalter: ohne NPCs
NH_NO_WALK = os.environ.get("NH_NO_WALK") == "1"  # Testschalter: ohne laufende NPCs (stehende bleiben)
MOB = None  # (xfbin, {pfad: Storm-4-Modell}, [NPCs]) - build_mobs()


def build_mobs():
    global MOB
    if MOB is None:
        import mob_crowd
        import mob_walk
        s4 = [CpkBuilder(os.path.join(S4, "patch", "12", "data.cpk")), CpkBuilder(os.path.join(S4, "sim", "data2.cpk")),
              CpkBuilder(os.path.join(S4, "launch", "dataRegion.cpk"))]
        co = [CpkBuilder(os.path.join(DATA, "sim", "data2.cpk")), CpkBuilder(os.path.join(DATA, "launch", "data1.cpk.orig"))]

        def getter(bs):
            def g(path):
                for b_ in bs:
                    if path in b_.by_path:
                        return b_.get(path)
                raise KeyError(path)
            return g
        walkers = []
        if not NH_NO_MOB and not NH_NO_WALK:
            # laufende Bewohner (tools/mob_walk.py): Wege vorab auf dem Storm-4-Navigationsnetz, DLL bewegt sie
            walkers = mob_walk.build_walkers(getter(s4)("data/rpg/WIN64/advCommonParam.xfbin"),
                                             getter(s4)(mob_walk.NAV_FILE))
            for w in walkers:
                w["pos"], w["rot"] = mob_walk.start_pose(w)
        MOB = mob_crowd.build(getter(s4), getter(co), walkers=walkers) if not NH_NO_MOB else (None, {}, [])
        with open(os.path.join(HERE, "dll", "nh_walk_gen.h"), "wb") as f:
            f.write(mob_walk.c_header(walkers).encode("ascii"))
        for b_ in s4 + co:
            b_.close()
    return MOB


def mob_load_files():
    import mob_crowd
    _x, files, mobs = build_mobs()
    return ([mob_crowd.CO_MDL, *sorted(files), mob_crowd.OUT_FILE]) if mobs else []


SHOP = None  # v49: (xfbin, {pfad: Storm-4-Modell}, [Figuren]) - build_shop()


def build_shop():
    """v49: Verkaeuferin des Bandai-Warenhauses (Storm-4-Platzierung sa70g, tools/mob_crowd.build_area)."""
    global SHOP
    if SHOP is None:
        import mob_crowd
        s4 = [CpkBuilder(os.path.join(S4, "patch", "12", "data.cpk")), CpkBuilder(os.path.join(S4, "sim", "data2.cpk")),
              CpkBuilder(os.path.join(S4, "launch", "dataRegion.cpk"))]
        co = [CpkBuilder(os.path.join(DATA, "sim", "data2.cpk")), CpkBuilder(os.path.join(DATA, "launch", "data1.cpk.orig"))]

        def getter(bs):
            def g(path):
                for b_ in bs:
                    if path in b_.by_path:
                        return b_.get(path)
                raise KeyError(path)
            return g
        SHOP = mob_crowd.build_area(getter(s4), getter(co))
        for b_ in s4 + co:
            b_.close()
    return SHOP


def shop_load_files():
    import mob_crowd
    _x, files, mobs = build_shop()
    return [*sorted(files), mob_crowd.SHOP_OUT_FILE] if mobs else []


def idle_file(code):
    return "data/rpg/%sbod1r.xfbin" % code


def run_file(code):
    return "data/rpg/nh_%srun.xfbin" % code
# Testschalter NH_MAP=SA70B: das dichte Abenteuer-Dorf (Haeuser, Baeume, Park, Narutos Haus, 24 Objekte)
# statt der leeren Story-Variante SA70A (Tor/Trainingsplatz/Story-Ende-Konoha).
if os.environ.get("NH_MAP", "").upper() == "SA70B":
    ADV_NEW = [("STAGE_SA70A_AREA90", "STAGE_SA70B_AREA01",
                ["STAGE_SA70B_AREA01", "STAGE_SA70B_AREA02", "STAGE_SA70Z_SKY01"]), SHOP_STAGE_NEW]
    S4_STAGE_FILES = S4_STAGE_FILES + ["data/stage/sa70b.xfbin"]
PATCH_CPK = "data/patch/171/common.cpk"
STA_NUM = 29  # wie ads_s010_sta_020
# Bildaufbau wie Storm-4-Bild (Minimap-Abgleich): Platz hinter dem Tor (Boden z = 0, Waende x = -1110..+1400),
# Blick die ganze Hauptstrasse hinauf zum Hokage-Felsen (y ~ 56 000). Kamera niedrig hinter der Figur wie in Storm 4.
# Muss zu fl_reset/fl_camera in dll/ninjaheroes.c passen (FL_CAM_DIST 600, Hoehe 205, Ziel 100, FOV 58).
POS = (0.0, 1000.0, 0.0)
START_YAW = 90.0                     # Blick die Strasse hinauf (+Y)
CAM_EYE = (0.0, 400.0, 205.0)        # v44: 600 cm hinter, 2,05 m hoch, ~10° Neigung wie Storm 4 (die DLL fuehrt nach)
CAM_TGT = (0.0, 1000.0, 100.0)
CAM_FOV = 58.0  # ccSetCameraByCoord-FOV ist WAAGERECHT (v19-Bild: 35 -> ~20° Höhe); 58 -> ~35° Höhe wie Storm 4
HOLD_FRAMES = 2000000  # Freilauf: das Skript wartet, die DLL steuert Figur/Kamera und beendet die Szene


def read_orig(rel):
    p = os.path.join(DATA, SRC[rel])
    p = p + ".orig" if os.path.exists(p + ".orig") else p
    b = CpkBuilder(p)
    d = b.get(rel)
    b.close()
    return d


# ---------------- xfbin: Binaer-Chunks ----------------
def binary_chunk(x, d, name=None):
    for pg in x.pages:
        for (t, pa, na, pos, size) in pg["chunks"]:
            if t == "nuccChunkBinary" and (name is None or na == name):
                return pg, pos, size
    raise KeyError(name)


def replace_binary(x, d, payload, name=None):
    """Inhalt eines nuccChunkBinary ersetzen (Chunk-Kopf: u32 groesse, u32 map, u16 ver, u16)."""
    pg, pos, size = binary_chunk(x, d, name)
    raw = bytearray(pg["raw"])
    start = pos - pg["chunks"][0][3]  # Lage im Seiten-Rohdatenblock
    assert raw[start + 12:start + 12 + size] == d[pos + 12:pos + 12 + size]
    hdr = bytearray(raw[start:start + 12])
    struct.pack_into(">I", hdr, 0, len(payload))
    pg["raw"] = bytes(raw[:start] + hdr + payload + raw[start + 12 + size:])


def add_binary_page(x, d, template_name, new_path, new_name, payload):
    """Neue Seite nach dem Muster der Seite von template_name (Null, Binary, Page) mit eigenem Pfad/Namen."""
    pg, pos, size = binary_chunk(x, d, template_name)
    refs = x.page_refs(pg)
    # Map-Liste der Seite: Binary-Eintrag durch neuen Pfad/Namen ersetzen
    start = pg["chunks"][0][3]
    raw = bytearray()
    p = 0
    src = pg["raw"]
    while p < len(src):
        sz = struct.unpack_from(">I", src, p)[0]
        hdr, body = src[p:p + 12], src[p + 12:p + 12 + sz]
        if p + start == pos:
            hdr = bytearray(hdr)
            struct.pack_into(">I", hdr, 0, len(payload))
            body = payload
        raw += hdr + body
        p += 12 + sz
    for t, pa, na in refs:
        if t == "nuccChunkBinary":
            pa, na = new_path, new_name
        x.map_idx.append(x._map(t, pa, na))
    x.pages.append(dict(map_off=None, map_count=pg["map_count"], ext_off=None, ext_count=pg["ext_count"],
                        raw=bytes(raw), chunks=[]))
    assert pg["ext_count"] == 0


def bin_body(x, d, name=None):
    pg, pos, size = binary_chunk(x, d, name)
    return d[pos + 12:pos + 12 + size]


# ---------------- Parameter-Binaerdaten ----------------
def align8(b):
    return b + b"\0" * (-len(b) % 8)


def cstr(s):
    return s.encode("ascii") + b"\0"


def add_entries(body, entry_size, new_entries):
    """body = Chunk-Inhalt (u32 BE Laenge + Daten). Daten: u32 ver, u32 anzahl, u64 8, Eintraege ab 0x10, danach Pool.
    new_entries: Funktion(entry_pos, pool_pos) -> (entry_bytes, pool_bytes) je neuer Eintrag."""
    B = bytearray(body[4:])
    assert struct.unpack_from(">I", body, 0)[0] == len(B)
    ver, n, eoff = struct.unpack_from("<IIQ", B, 0)
    assert eoff == 8
    table_end = 0x10 + n * entry_size
    shift = entry_size * len(new_entries)
    # vorhandene Eintraege: alle Zeigerfelder (8-Byte) zeigen in den Pool -> +shift
    entries = bytearray(B[0x10:table_end])
    pool = bytearray(B[table_end:])
    for i in range(n):
        for f in range(0, entry_size, 8):
            o = i * entry_size + f
            v = struct.unpack_from("<Q", entries, o)[0]
            if f in PTR_FIELDS[entry_size] and v:
                struct.pack_into("<Q", entries, o, v + shift)
    pool = bytearray(align8(bytes(pool)))
    new_tab = bytearray()
    for k, mk in enumerate(new_entries):
        epos = table_end + k * entry_size
        ppos = table_end + shift + len(pool)
        eb, pb = mk(epos, ppos)
        assert len(eb) == entry_size
        new_tab += eb
        pool += align8(pb)
    out = bytearray(struct.pack("<IIQ", ver, n + len(new_entries), 8)) + entries + new_tab + pool
    return struct.pack(">I", len(out)) + bytes(out)


PTR_FIELDS = {0x18: (0x00, 0x10), 0x30: (0x00, 0x10, 0x18, 0x20, 0x28)}


def sta_param_entry(name):
    l_path = f"data/no_release/sta/nh/{name}_l.lua"
    m_path = f"data/no_release/sta/nh/{name}.lua"

    def mk(epos, ppos):
        nm = align8(cstr(name))
        sub_pos = ppos + len(nm)
        lp_pos = sub_pos + 0x28
        lp = align8(cstr(l_path))
        mp_pos = lp_pos + len(lp)
        sub = struct.pack("<QQQQQ", lp_pos - sub_pos, mp_pos - (sub_pos + 8), 0, 0, 0)
        entry = struct.pack("<QQQ", ppos - epos, 1, sub_pos - (epos + 0x10))
        return entry, nm + sub + lp + cstr(m_path)
    return mk


def sta_stage_entry(name, stages):
    def mk(epos, ppos):
        nm = align8(cstr(name))
        pool, ptrs = nm, []
        for k, st in enumerate(stages[:4]):
            ptrs.append(ppos + len(pool) - (epos + 0x10 + 8 * k))
            pool += align8(cstr(st))
        ptrs += [0] * (4 - len(ptrs))
        entry = struct.pack("<QQ4q", ppos - epos, STA_NUM, *ptrs)
        return entry, pool
    return mk


# ---------------- Haeuser: volle Platzhalter-Gruppe je Gebiet ----------------
# sa70a_areaNN_dmyMM = Haeuser von Gebiet NN, gesehen aus Gebiet MM (Fernsicht: dmy01 von Gebiet 03 nur 8 von 45).
# Die Stage nimmt fuer jedes Gebiet die Gruppe ..._dmy01 (Haus-Protokoll v25: genau deren Haeuser angelegt) ->
# Namen tauschen: ..._dmy01 <-> ..._dmyNN (volle Gruppe des Gebiets selbst, wie Storm 4 im eigenen Gebiet).
HOUSE_SETS = {"02": "02", "03": "03", "04": "04"}


def full_house_sets(data):
    x = Xfbin.parse(data)

    def houses(clump):
        for pg in x.pages:
            if any(c[0] == "nuccChunkClump" and c[2] == clump for c in pg["chunks"]):
                return {r[2] for r in x.page_refs(pg) if r[0] == "nuccChunkCoord" and "_dmy_" in r[2]}
        raise KeyError(clump)
    for area, full in HOUSE_SETS.items():
        a, b = "sa70a_area%s_dmy01" % area, "sa70a_area%s_dmy%s" % (area, full)
        ha, hb = houses(a), houses(b)
        assert ha <= hb, (area, sorted(ha - hb)[:4])  # volle Gruppe enthaelt die Fernsicht-Gruppe
        for lst, (sa, sb) in ((x.names, (a, b)), (x.paths, (r"s\a\70\a\max\%s.max" % a, r"s\a\70\a\max\%s.max" % b))):
            assert lst.count(sa) == 1 and lst.count(sb) == 1, (sa, sb)
            i, j = lst.index(sa), lst.index(sb)
            lst[i], lst[j] = sb, sa
        print("  Haeuser Gebiet %s: %d statt %d (Gruppe %s)" % (area, len(hb), len(ha), b))
    out = x.serialize()
    y = Xfbin.parse(out)
    assert y.serialize() == out
    for area, full in HOUSE_SETS.items():  # neu eingelesen: dmy01 = volle Gruppe, dmyNN = Fernsicht-Gruppe
        x = y
        assert houses("sa70a_area%s_dmy01" % area) >= houses("sa70a_area%s_dmy%s" % (area, full))
        assert len(houses("sa70a_area%s_dmy01" % area)) > len(houses("sa70a_area%s_dmy%s" % (area, full)))
    return out


# ---------------- AdvStageInfo (Format wie StageInfo: ver 1010, Eintrag 0x130, Objekt 0xB0) ----------------
# Zeigerfelder eines Eintrags (selbst-relativ, vom Spiel in 0xa7bce0 in absolute Adressen umgerechnet):
#   0x00 Name, 0x08 Bild, 0x10 Bereichs-Text, 0x20 Dateiliste (Anzahl 0x18), 0x30 Objekte (Anzahl 0x28),
#   0x118 Nachbar-Liste L1 (Anzahl 0x110, je 0x10: Name, 2 float), 0x128 Nachbar-Liste L2 (Anzahl 0x120, je Name)
# Objekt (0xB0): Zeiger bei 0x00 0x08 0x10 0x18 0x38 0x40 0x50 0x60 0x78 0x88 0x90 0xA0 (alle Texte, nie 0)
ADV_ENTRY = 0x130
ADV_REC = 0xB0
ADV_ENTRY_PTRS = (0x00, 0x08, 0x10, 0x20, 0x30, 0x118, 0x128)
ADV_REC_PTRS = (0x00, 0x08, 0x10, 0x18, 0x38, 0x40, 0x50, 0x60, 0x78, 0x88, 0x90, 0xA0)
NUL = bytes(1)


def _q(d, o):
    return struct.unpack_from("<q", d, o)[0]


def _cs(d, o):
    return bytes(d[o:d.index(NUL, o)])


def adv_find(d, name):
    for i in range(struct.unpack_from("<I", d, 4)[0]):
        e = 0x10 + i * ADV_ENTRY
        if _cs(d, e + _q(d, e)) == name.encode():
            return e
    raise KeyError(name)


def adv_decode(d):
    """Alle Eintraege inhaltlich (ohne Lageabhaengigkeit) -> Liste von dicts, zum Vergleich vorher/nachher."""
    out = []
    for i in range(struct.unpack_from("<I", d, 4)[0]):
        e = 0x10 + i * ADV_ENTRY

        def s(f):
            return _cs(d, e + f + _q(d, e + f))
        nf, nr, n1, n2 = _q(d, e + 0x18), _q(d, e + 0x28), _q(d, e + 0x110), _q(d, e + 0x120)
        fl = e + 0x20 + _q(d, e + 0x20)
        rl = e + 0x30 + _q(d, e + 0x30)
        l1 = e + 0x118 + _q(d, e + 0x118)
        l2 = e + 0x128 + _q(d, e + 0x128)
        recs = []
        for r in range(nr):
            rs = rl + r * ADV_REC
            raw = bytearray(d[rs:rs + ADV_REC])
            strs = []
            for f in ADV_REC_PTRS:
                assert _q(d, rs + f), (i, r, f)
                strs.append(_cs(d, rs + f + _q(d, rs + f)))
                raw[f:f + 8] = bytes(8)
            recs.append((bytes(raw), tuple(strs)))
        out.append(dict(name=s(0), img=s(8), area=s(0x10),
                        files=[_cs(d, fl + 8 * k + _q(d, fl + 8 * k)) for k in range(nf)],
                        recs=recs, tail=bytes(d[e + 0x38:e + 0x110]),
                        l1=[(_cs(d, l1 + 16 * k + _q(d, l1 + 16 * k)), bytes(d[l1 + 16 * k + 8:l1 + 16 * k + 16]))
                            for k in range(n1)],
                        l2=[_cs(d, l2 + 8 * k + _q(d, l2 + 8 * k)) for k in range(n2)]))
    return out


def adv_add_entries(si, new, exclude=frozenset()):
    """new: [(name, vorlage, [quell-eintraege])] -> neue Eintraege hinten anhaengen.
    Vorlage liefert Dateiliste + Einstellungen (0x38..0x110), die Objekte aller Quell-Eintraege werden unveraendert
    hintereinander kopiert (Texte neu abgelegt), Nachbar-Listen leer (wie AREA01/SKY01)."""
    src = bytes(si)
    d = bytearray(si)
    ver, n = struct.unpack_from("<II", d, 0)
    assert ver == 1010 and _q(d, 8) == 8, (ver, _q(d, 8))
    end = 0x10 + n * ADV_ENTRY
    have = {_cs(d, 0x10 + i * ADV_ENTRY + _q(d, 0x10 + i * ADV_ENTRY)) for i in range(n)}
    for nm, _t, _s in new:
        assert nm.encode() not in have, nm
    for o in range(end, len(d) - 7, 8):  # kein Zeiger aus dem Datenteil in die Eintragstabelle
        v = _q(d, o)
        assert not (v < 0 and 0x10 <= o + v < end), hex(o)
    shift = len(new) * ADV_ENTRY
    for i in range(n):
        e = 0x10 + i * ADV_ENTRY
        for f in ADV_ENTRY_PTRS:
            v = _q(d, e + f)
            if v:
                assert e + f + v >= end, (hex(e), hex(f))
                struct.pack_into("<q", d, e + f, v + shift)
    d[end:end] = bytes(shift)
    base = (len(d) + 15) & ~15
    d += bytes(base - len(d))
    blob = bytearray()
    fix = []

    def put(b):
        off = len(blob)
        blob.extend(b + NUL)
        while len(blob) % 8:
            blob.append(0)
        return off
    entries = []
    for j, (nm, tmpl, sources) in enumerate(new):
        te = adv_find(src, tmpl)
        new_e = end + j * ADV_ENTRY
        nf = _q(src, te + 0x18)
        fl = te + 0x20 + _q(src, te + 0x20)
        files = [_cs(src, fl + 8 * k + _q(src, fl + 8 * k)) for k in range(nf)]
        recs = []
        for sname in sources:
            se = adv_find(src, sname)
            rl = se + 0x30 + _q(src, se + 0x30)
            for r in range(_q(src, se + 0x28)):
                rs = rl + r * ADV_REC
                strs = {}
                for f in ADV_REC_PTRS:
                    assert _q(src, rs + f), (sname, r, f)
                    strs[f] = _cs(src, rs + f + _q(src, rs + f))
                if strs[0x08].decode() in exclude:
                    continue
                recs.append((src[rs:rs + ADV_REC], strs))
        fl_off = len(blob)
        blob.extend(bytes(8 * nf))
        rec_off = len(blob)
        for raw, _st in recs:
            blob.extend(raw)
        for r, (_raw, strs) in enumerate(recs):
            for f, txt in strs.items():
                fix.append((base + rec_off + r * ADV_REC + f, put(txt)))
        for k, fn in enumerate(files):
            fix.append((base + fl_off + 8 * k, put(fn)))
        offs = {0x00: put(nm.encode()), 0x08: put(_cs(src, te + 8 + _q(src, te + 8))),
                0x10: put(_cs(src, te + 0x10 + _q(src, te + 0x10))), 0x20: fl_off, 0x30: rec_off}
        entry = bytearray(src[te:te + ADV_ENTRY])
        struct.pack_into("<q", entry, 0x18, nf)
        struct.pack_into("<q", entry, 0x28, len(recs))
        for f in (0x110, 0x118, 0x120, 0x128):
            struct.pack_into("<q", entry, f, 0)
        entries.append((new_e, entry, offs))
    d += blob
    for pos, tgt in fix:
        struct.pack_into("<q", d, pos, base + tgt - pos)
    for new_e, entry, offs in entries:
        for f, tgt in offs.items():
            struct.pack_into("<q", entry, f, base + tgt - (new_e + f))
        d[new_e:new_e + ADV_ENTRY] = entry
    struct.pack_into("<I", d, 4, n + len(new))
    return bytes(d)


def adv_verify(old, new_d, new, exclude=frozenset()):
    """Alte Eintraege inhaltlich unveraendert, neue = Vorlage + kopierte Objekte, alle Zeiger im Datenbereich."""
    a, b = adv_decode(old), adv_decode(new_d)
    assert len(b) == len(a) + len(new)
    for i, ea in enumerate(a):
        assert b[i] == ea, ("Eintrag veraendert", ea["name"])
    for j, (nm, tmpl, sources) in enumerate(new):
        e = b[len(a) + j]
        t = next(x for x in a if x["name"] == tmpl.encode())
        want = [r for sname in sources for r in next(x for x in a if x["name"] == sname.encode())["recs"]
                if r[1][1].decode() not in exclude]
        assert e["name"] == nm.encode() and e["files"] == t["files"] and e["tail"] == t["tail"]
        assert e["img"] == t["img"] and e["area"] == t["area"] and e["recs"] == want and not e["l1"] and not e["l2"]
        print("  AdvStageInfo %s: %d Dateien, %d Objekte (%s)" % (nm, len(e["files"]), len(e["recs"]),
                                                               ", ".join(r[1][1].decode() for r in e["recs"])))
    return True


# ---------------- Szenen-Skripte ----------------
def load_script(code, model=None, shop=False):
    s = Script()
    # v46: Kostuem-Modell nach der Grundfigur (wie native Vorlage: 1sskbod1, dann 1ssybod1)
    costume_files = [f"data/spc/{model}bod1.xfbin"] if model and model != code else []
    # v49: im Laden statt der Konoha-Bewohner die Verkaeuferin
    kid = code in KIDS
    # v74: Erwachsene ohne Umbinden -> keine Hilfs-Skelette; v78: Buergerlauf (umgebunden) braucht 1cmnbod1
    helpers = [WALK_HELPER, RUN_HELPER] if kid else ([WALK_HELPER] if adults()[code]["motion"].get("cmn") else [])
    extra = EXTRA_LOAD.get(code, []) if kid else adults()[code]["extra"]
    for f in (f"data/spc/{code}bod1.xfbin", *costume_files, f"data/spc/{code}bod1c.xfbin",
              "data/effect/1efcmn.xfbin", *helpers, *extra,
              idle_file(code), run_file(code), walk_file(code), sprint_file(code),
              *(shop_load_files() if shop else mob_load_files()), *([] if shop else list(NB_FX_LOAD))):
        s.call("ccLoadFile", f)
    return s.build()


# v50: Laden-Kamera am Szenenstart wie fl_camera_shop in dll/ninjaheroes.c (aus dem Storm-4-Bild 2 ausgemessen: Auge
# in der Nordost-Ecke, 185 cm hoch, FOV 47,6 waagerecht, Blick zur Figur - 6°, Fuesse 10,5° unter der Bildmitte;
# noerdlich von y -485 rutscht das Auge 0,6 x mit nach Sueden, damit die Pflanze nicht vor der Figur steht).
# Licht wie die native Innenraum-Szene d4_c010_s020_sta_030 (Konoha-Innenraum STAGE_SA82H).
SHOP_CAM_X, SHOP_CAM_Y, SHOP_CAM_H, SHOP_CAM_FOV, SHOP_CAM_YAWOFS, SHOP_CAM_FEET = 490.0, 14.0, 185.0, 47.6, -6.0, 10.5
SHOP_CAM_RAIL_Y0, SHOP_CAM_RAIL_K = -485.0, 0.6


def shop_camera(x, y, z):
    ey = SHOP_CAM_Y - SHOP_CAM_RAIL_K * max(0.0, y - SHOP_CAM_RAIL_Y0)
    ez = z + SHOP_CAM_H
    dh = max(1.0, math.hypot(x - SHOP_CAM_X, y - ey))
    ry = math.atan2(y - ey, x - SHOP_CAM_X) + math.radians(SHOP_CAM_YAWOFS)
    rp = math.atan2(-SHOP_CAM_H, dh) + math.radians(SHOP_CAM_FEET)
    return ((SHOP_CAM_X, ey, ez), (SHOP_CAM_X + math.cos(ry) * dh, ey + math.sin(ry) * dh, ez + math.tan(rp) * dh))


def shop_main_script(code, costume=0):
    import gen_shop_col
    import mob_crowd
    sx, sy, sz, syaw = gen_shop_col.spawn()
    s = Script()
    s.call("ccStartStandDemoMode")
    s.call("ccSetFade", -16777216.0, 0, 1, 1)
    s.call("ccChangeStage", float(stage_id(SHOP_STAGES[0])), False, 1.0, True)
    s.call("ccSetAdvStageOffset", 0, 0, 0, 0, 0, 0, 1.0)
    s.call("ccSetBgPlAmbient", -7899036.0, -10197936.0)
    s.call("ccSetEffAmbient", -41.0, -1.0)
    s.call("ccSetBrightnessRate", 0.1)
    s.call("ccSetContrastRate", 1.2)
    s.call("ccSetLightColor", -4942206.0, -11513776.0)
    s.call("ccSetShadowDirc", -100, -300, 400)
    s.call("ccInitShadow", -10854551.0)
    s.call("ccInitFog", -12165276.0, 0, 1000, 0.2)
    s.call("ccSetColorConvIndex", 0)
    s.call("ccInitColorConv", 3, 0.1, 0.2, 0.05)
    s.call("ccInitGlare", 0.5, 0.5, 1.0)
    s.call("ccInitSoftFocus", 0.3)
    s.call("ccSetEnableLensFlare", False)
    s.call("ccSetZRange", 10, 50000)                         # Innenraum: Pflanze/Tische nah vor der Kamera
    s.call("ccEnableLightDirection", -1500, 8800, 5600)
    for m in build_shop()[2]:
        s.call("ccCreateAnmObjectWithPosRotScale", m["name"], mob_crowd.SHOP_OUT_FILE, m["name"],
               float(m["pos"][0]), float(m["pos"][1]), float(m["pos"][2]), 0.0, 0.0, float(m["rot"]), 1.0)
    if costume:
        s.call("ccCreateCast", float(char_id(code)), code, float(costume))
    else:
        s.call("ccCreateCastByChunk", code, f"data/spc/{code}bod1.xfbin", f"{code}bod1")
    s.call("ccMoveDemoCast", code, float(sx), float(sy), float(sz), 0, 0)
    s.call("ccMoveDemoCastDirection", code, 0, 0, float(syaw), 0, 0)
    s.call("ccSetCastIsEntryFootEffect", code, False)
    s.call("ccSetCastMotionWithInterpolation", code, idle_file(code), code + "nut0", 0)
    s.call("ResetDynamics", code)
    eye, tgt = shop_camera(sx, sy, sz)
    s.call("ccStartCamera", 0)
    s.call("ccSetCameraByCoord", *(float(v) for v in eye), *(float(v) for v in tgt), SHOP_CAM_FOV, 0)
    s.call("ccSetFade", -16777216.0, 60, 1, 0)
    s.wait(60)
    s.wait(HOLD_FRAMES)
    s.call("ccSetFade", -16777216.0, 60, 0, 1)
    s.wait(60)
    s.call("ccEndStandDemoMode")
    s.call("ccDeleteCast", code)
    for m in build_shop()[2]:
        s.call("ccDeleteAnm", m["name"])
    s.call("ccClearStage")
    s.call("ccStartCamera", 0)
    s.call("ccSetCameraByCoord", 0, 0, 0, 0, 0, 0, 45, 0)
    return s.build()


def main_script(code, costume=0):
    s = Script()
    s.call("ccStartStandDemoMode")
    s.call("ccSetFade", -16777216.0, 0, 1, 1)                # sofort schwarz (wie Szenenbeginn nativ)
    # Stage aktivieren wie alle nativen Abenteuer-Szenen (sonst nur Teil-Aufbau durch ccStartStandDemoMode)
    s.call("ccChangeStage", float(STAGE_ID), False, 1.0, True)
    s.call("ccSetAdvStageOffset", 0, 0, 0, 0, 0, 0, 1.0)
    # Licht/Umgebung/Kamera-Sichtweite wie native R2B-Konoha-Tagesszene d2_c010_s010_sta_010
    s.call("ccSetBgPlAmbient", -7895156.0, -12163976.0)
    s.call("ccSetEffAmbient", -41.0, -1.0)
    s.call("ccSetBrightnessRate", 0.06)
    s.call("ccSetContrastRate", 1.25)
    s.call("ccSetLightColor", -1.0, -8887196.0)
    s.call("ccSetShadowSettings", True, False, 0, True, 100, -250, 400, False, 0, 0, 0, 0)
    s.call("ccInitShadow", -10854551.0)
    s.call("ccInitFog", -10182486.0, 2000, 10000, 0.2)
    s.call("ccSetColorConvIndex", 0)
    s.call("ccInitColorConv", 3, 0.1, 0.2, 0.05)
    s.call("ccInitGlare", 0.5, 0.5, 1.0)
    s.call("ccInitSoftFocus", 0.3)
    s.call("ccInitDof", 200, 200, 30000, 0.6, True)
    s.call("ccSetEnableLensFlare", False)
    s.call("ccSetShadowSettings", True, False, 0, False, 0, 0, 0, True, 2400, 9000, 12000, 20000)
    s.call("ccSetZRange", 100, 500000)                       # Sichtweite 5 km (Hokage-Felsen ~550 m entfernt)
    s.call("ccEnableLightDirection", -100, -250, 400)
    # NPCs (Storm 4): wie native Mengen per ccCreateAnmObjectWithPosRotScale(Objekt, Datei, Anm, x, y, z, rx, ry, rz,
    # Groesse); Drehung um z = Storm-4-Platzierungswinkel (nativ z. B. d4_c060_s010_sta_010: 0, 0, 115)
    import mob_crowd
    for m in build_mobs()[2]:
        s.call("ccCreateAnmObjectWithPosRotScale", m["name"], mob_crowd.OUT_FILE, m["name"],
               float(m["pos"][0]), float(m["pos"][1]), float(m["pos"][2]), 0.0, 0.0, float(m["rot"]), 1.0)
    # Figur
    if costume:  # v46: Kostuem wie native Vorlage ads_s010_sta_020 (ccCreateCast(PL_ID_1SSK, "1ssk", 3))
        s.call("ccCreateCast", float(char_id(code)), code, float(costume))
    else:
        s.call("ccCreateCastByChunk", code, f"data/spc/{code}bod1.xfbin", f"{code}bod1")
    s.call("ccMoveDemoCast", code, POS[0], POS[1], POS[2], 0, 0)
    s.call("ccMoveDemoCastDirection", code, 0, 0, START_YAW, 0, 0)
    s.call("ccSetCastIsEntryFootEffect", code, False)
    s.call("ccSetCastMotionWithInterpolation", code, idle_file(code), code + "nut0", 0)
    s.call("ResetDynamics", code)
    # Kamera
    s.call("ccStartCamera", 0)
    s.call("ccSetCameraByCoord", *CAM_EYE, *CAM_TGT, CAM_FOV, 0)
    s.call("ccSetFade", -16777216.0, 60, 1, 0)               # einblenden (wie nativ)
    s.wait(60)
    s.wait(HOLD_FRAMES)
    s.call("ccSetFade", -16777216.0, 60, 0, 1)               # ausblenden
    s.wait(60)
    s.call("ccEndStandDemoMode")
    s.call("ccDeleteCast", code)
    for m in build_mobs()[2]:
        s.call("ccDeleteAnm", m["name"])
    s.call("ccClearStage")                                   # wie native Szenen am Ende
    s.call("ccStartCamera", 0)
    s.call("ccSetCameraByCoord", 0, 0, 0, 0, 0, 0, 45, 0)
    return s.build()


def chunk_payload(lua):
    return struct.pack(">I", len(lua)) + lua


def scenes():
    """[(Szenenname, code, kostuem, modell)]: je Kind die Grundszene + je Kostuem > 0 eine eigene (v46)."""
    out = [(scene_name(c), c, 0, c) for c in KIDS + sorted(adults())]
    out += [(scene_name(c, k), c, k, m) for c, k, m in all_costumes()]
    return out


def shop_scenes():
    """v49: [(Szenenname, code, kostuem, modell)] fuer das Bandai-Warenhaus, gleiche Kinder/Kostueme wie scenes()."""
    return [(shop_scene_name(c, k), c, k, m) for _n, c, k, m in scenes()]


def main():
    import gen_shop_col
    gen_shop_col.main()  # v49: dll/nh_shop_col.h (Laden-Kollision + Tueren) neu erzeugen
    names = [s[0] for s in scenes()]
    shop_names = [s[0] for s in shop_scenes()]
    out = {}
    # 1. staParam
    rel = "data/rpg/staParam.xfbin"
    d = read_orig(rel)
    x = Xfbin.parse(d)
    assert x.serialize() == d
    body = bin_body(x, d)
    assert add_entries(body, 0x18, []) == body, "staParam Roundtrip"
    replace_binary(x, d, add_entries(body, 0x18, [sta_param_entry(n) for n in names + shop_names]))
    out[rel] = x.serialize()
    # 2. advStaStageParam
    rel = "data/adv/param/advStaStageParam.bin.xfbin"
    d = read_orig(rel)
    x = Xfbin.parse(d)
    assert x.serialize() == d
    body = bin_body(x, d)
    assert add_entries(body, 0x30, []) == body, "advStaStageParam Roundtrip"
    replace_binary(x, d, add_entries(body, 0x30, [sta_stage_entry(n, STAGES) for n in names] +
                                     [sta_stage_entry(n, SHOP_STAGES) for n in shop_names]))
    out[rel] = x.serialize()
    # 3. sta_script
    rel = "data/sta/sta_script.xfbin"
    d = read_orig(rel)
    x = Xfbin.parse(d)
    assert x.serialize() == d
    for n, code, costume, model in scenes():
        add_binary_page(x, d, "ads_s010_sta_020", f"sta/{n}.bin", n, chunk_payload(main_script(code, costume)))
        add_binary_page(x, d, "ads_s010_sta_020_l", f"sta/{n}_l.bin", n + "_l",
                        chunk_payload(load_script(code, model)))
    for n, code, costume, model in shop_scenes():  # v49: Bandai-Warenhaus
        add_binary_page(x, d, "ads_s010_sta_020", f"sta/{n}.bin", n, chunk_payload(shop_main_script(code, costume)))
        add_binary_page(x, d, "ads_s010_sta_020_l", f"sta/{n}_l.bin", n + "_l",
                        chunk_payload(load_script(code, model, shop=True)))
    print("  Szenen: %d (%d Kinder, %d Erwachsene, %d Kostueme) + %d Laden-Szenen" % (
        len(names), len(KIDS), len(adults()), len(all_costumes()), len(shop_names)))
    print("  Erwachsene ohne Hub-Szene: %s" % ", ".join("%s (%s)" % c for c in ADULT_SKIP))
    out[rel] = x.serialize()
    # 4. AdvStageInfo: Sammel-Eintraege fuer ganz Konoha
    rel = "data/stage/AdvStageInfo.bin.xfbin"
    d = read_orig(rel)
    x = Xfbin.parse(d)
    assert x.serialize() == d
    body = bin_body(x, d, "advStageInfo")
    old = body[4:]
    assert struct.unpack_from(">I", body, 0)[0] == len(old)
    keep = [s for s in os.environ.get("NH_KEEP_OBJ", "").split(",") if s]
    if keep:  # Testschalter: nur Objekte behalten, deren Name einen der Teile enthaelt
        global ADV_EXCLUDE
        all_obj = {r[1][1].decode() for e in adv_decode(old) for r in e["recs"]}
        ADV_EXCLUDE = {n for n in all_obj if not any(k in n for k in keep)}
        print("NH_KEEP_OBJ: %d von %d Objekten behalten" % (len(all_obj) - len(ADV_EXCLUDE), len(all_obj)))
    new_si = adv_add_entries(old, ADV_NEW, ADV_EXCLUDE)
    replace_binary(x, d, struct.pack(">I", len(new_si)) + new_si, "advStageInfo")
    out[rel] = x.serialize()
    # 5. Patch-Archiv mit den Storm-4-Konoha-Dateien
    from cpk_new import build_cpk, read_back
    b = CpkBuilder(os.path.join(S4, "sim", "stage2.cpk"))
    s4files = {f: b.get(f) for f in S4_STAGE_FILES}
    s4files["data/stage/sa70a.xfbin"] = full_house_sets(s4files["data/stage/sa70a.xfbin"])
    from rev_cpk import extract_bytes
    import kid_motion
    rev = extract_bytes(os.path.join(REV, "data.cpk"), [REV_RUN, REV_WALK] + [idle_file(c) for c in KIDS])
    run_src = kid_motion.subset(rev[REV_RUN], {"2knkrun0"})
    cb = CpkBuilder(os.path.join(DATA, "launch", "data1.cpk.orig"))
    helper = set(Xfbin.parse(cb.get(RUN_HELPER)).defining_page())
    walk_skel = cb.get(WALK_HELPER)
    walk_helper = set(Xfbin.parse(walk_skel).defining_page())
    motion = {}
    for code in KIDS:
        # v46: Gehen (Revolution 1cmnwlk0) wie das Rennen umbinden, alle Kindmodelle zeichnen, verlangsamen
        kd = set(Xfbin.parse(cb.get("data/spc/%sbod1.xfbin" % code)).defining_page())
        for f in EXTRA_LOAD.get(code, []):
            kd |= set(Xfbin.parse(cb.get(f)).defining_page())
        im = kid_motion.anim_models(rev[idle_file(code)], code + "nut0")
        wsrc = kid_motion.subset(rev[REV_WALK], {walk_src(code)})
        mm, left = kid_motion.model_map(wsrc, "1cmn", code, kd, im)
        wf = kid_motion.retarget(wsrc, "1cmn", code, kd, mm)
        wf, (w_fix, w_bob, _w_keep) = kid_motion.fix_bone_lengths(wf, walk_anm(code), code,
                                                                   cb.get("data/spc/%sbod1.xfbin" % code), walk_skel,
                                                                   "1cmn")
        assert w_fix > 60 and w_bob >= 3, (code, w_fix, w_bob)
        keys = {k[2]: k for k in kd if k[0] == "nuccChunkModel"}
        wf = kid_motion.add_models(wf, walk_anm(code), [keys[m] for m in left])
        wf, walk_frames = kid_motion.slow_down(wf, walk_anm(code), WALK_SLOW)
        kid_motion.check(wf, code, kd | walk_helper)
        wy = Xfbin.parse(wf)
        wdrawn = {n for pg in wy.pages for t, p, n in wy.page_refs(pg) if t == "nuccChunkModel"}
        assert set(im) <= wdrawn, (code, sorted(set(im) - wdrawn))
        s4files[walk_file(code)] = wf
        duel_src = cb.get("data/spc/%sbod1c.xfbin" % code)
        duel = foot_speed(duel_src, code + "run1")
        # v48: Sprint = Duell-Rennen 3x langsamer, eigene Datei/Name (Seite 0 der Quelle bleibt fuer den Null-Chunk)
        sf = kid_motion.subset(duel_src, {code + "run1"})
        sf = kid_motion.rename_anms(sf, {c[2]: (sprint_anm(code) if c[2] == code + "run1" else c[2].replace(code, code + "nhs", 1))
                                         for pg in Xfbin.parse(sf).pages for c in pg["chunks"] if c[0] == "nuccChunkAnm"})
        sf, spr_frames = kid_motion.slow_down(sf, sprint_anm(code), SPRINT_SLOW)
        sy = Xfbin.parse(sf)
        for pg in sy.pages:  # Seite 0 bleibt nativ (Verweise wie in der geladenen <code>bod1c.xfbin)
            if sprint_anm(code) not in [c[2] for c in pg["chunks"] if c[0] == "nuccChunkAnm"]:
                continue
            err = kid_motion.page_ext_errors(sy, sf, pg)
            assert not err, (code, err[:3])
            miss = {r for r in sy.page_refs(pg) if r[0] not in kid_motion.KEEP_TYPES and r[0] != "nuccChunkAnm"} - kd - set(sy.defining_page())
            assert not miss, (code, sorted(miss)[:4])
        s4files[sprint_file(code)] = sf
        spr_foot = foot_speed(sf, sprint_anm(code))
        motion[code] = dict(walk=foot_speed(wf, walk_anm(code), th=2.5, median=True), duel=duel, spr=spr_frames)
        print("  Gehen %s: %s (%d Bilder je Zyklus, Fuss %.2f cm/Bild), Duell-Rennen %srun1 Fuss %.1f cm/Bild, "
              "Sprint %s %d Bilder je Zyklus (Fuss %.1f cm/Bild)"
              % (code, walk_anm(code), walk_frames, motion[code]["walk"], code, duel, sprint_anm(code), spr_frames, spr_foot))
        assert 30 <= spr_frames <= 60 and abs(spr_foot * SPRINT_SLOW - duel) < 0.25 * duel, (code, spr_frames, spr_foot, duel)
        assert 0.3 < motion[code]["walk"] < 3.0 and 10.0 < duel < 40.0, (code, motion[code])
    with open(os.path.join(HERE, "dll", "nh_motion_gen.h"), "wb") as f:
        f.write(motion_header(motion).encode("ascii"))
    for code in KIDS:
        kd = set(Xfbin.parse(cb.get("data/spc/%sbod1.xfbin" % code)).defining_page())
        for f in EXTRA_LOAD.get(code, []):
            kd |= set(Xfbin.parse(cb.get(f)).defining_page())
        idle = rev[idle_file(code)]
        # v24: Konohamarus Modelle in der Modellliste -> Kind beim Rennen unsichtbar; jetzt die Kindmodelle der Steh-Animation
        im = kid_motion.anim_models(idle, code + "nut0")
        mm, left = kid_motion.model_map(run_src, "2knk", code, kd, im)
        rf = kid_motion.retarget(run_src, "2knk", code, kd, mm)
        # v26: Knochenlaengen des Kindes (sonst mit Konohamarus Laengen gestreckt)
        # v28: Ruhelagen aus den Skeletten (v26 nahm die Steh-Animation mit um 2 verschobenen Knochen-Indizes -> Arme und
        # Beine rutschten aus dem Koerper) und Animation langsamer (RUN_SLOW, passt zu FL_RUN in dll/ninjaheroes.c)
        rf, (n_fix, n_bob, n_keep) = kid_motion.fix_bone_lengths(rf, code + "nhrun0", code,
                                                                 cb.get("data/spc/%sbod1.xfbin" % code), cb.get(RUN_HELPER), "2knk")
        assert n_fix > 60 and n_bob >= 3, (code, n_fix, n_bob, n_keep)
        rf, run_frames = kid_motion.slow_down(rf, code + "nhrun0", RUN_SLOW)
        assert run_frames == round(18 * RUN_SLOW), run_frames
        s4files[run_file(code)] = rf
        kid_motion.check(rf, code, kd | helper)
        yr = Xfbin.parse(rf)
        drawn = {n for pg in yr.pages for t, p, n in yr.page_refs(pg) if t == "nuccChunkModel"}
        assert drawn <= set(im) and code + "00t0 body" in drawn, (code, sorted(drawn - set(im)))
        if left:
            print("  Hinweis %s: beim Rennen nicht gezeichnet: %s" % (code, ", ".join(left)))
        y = Xfbin.parse(idle)
        refs = {r for pg in y.pages for r in y.page_refs(pg)
                if r[0] in ("nuccChunkCoord", "nuccChunkClump", "nuccChunkModel", "nuccChunkMaterial")}
        assert not (refs - kd), (code, sorted(refs - kd)[:4])
        assert code + "nut0" in {c[2] for pg in y.pages for c in pg["chunks"] if c[0] == "nuccChunkAnm"}
        s4files[idle_file(code)] = idle
        print("  Bewegungen %s: Stehen %snut0 (Revolution), Rennen %snhrun0 (Konohamaru, %d Knochen auf Kindlaenge, "
              "%d mit Wippen, %d Bilder je Zyklus)" % (code, code, code, n_fix, n_bob, run_frames))
    # v61: zufaellige Herausforderer (tools/nb_pool.py) - Steh-Animationen aller Pool-Figuren ins Patch-Archiv
    # (Kinder haben ihre Datei schon, gleiche Quelle mit <code>nut0); die DLL laedt Modell + Animation der gewuerfelten
    # Figur selbst ueber den Ressourcenverwalter (nicht mehr per ccLoadFile im Hub-Skript).
    import nb_pool
    pool, pool_files, pool_skip = nb_pool.build()
    assert any(p[0] == NB_CODE for p in pool) and len(pool) >= 60, len(pool)
    for f, data in pool_files.items():
        if f not in s4files:
            s4files[f] = data
    for code, a in sorted(adults().items()):  # v74: Rennen/Gehen/Sprint der Erwachsenen
        assert idle_file(code) in s4files, code
        for f, data in a["files"].items():
            assert f not in s4files, f
            s4files[f] = data
        m = a["motion"]
        print("  Erwachsen %s: Rennen %.1f cm/Bild (%d Bilder), Gehen %s %.2f cm/Bild, Sprint %d Bilder" % (
            code, m["run"], m["run_frames"], m["wsrc"], m["walk"], m["spr"]))
    with open(os.path.join(HERE, "dll", "nh_nb_pool_gen.h"), "wb") as f:
        f.write(nb_pool.header(pool))
    print("  Herausforderer-Pool: %d Figuren (%d mit Zubehoer), %d ausgelassen: %s" % (
        len(pool), sum(1 for p in pool if p[3]), len(pool_skip), ", ".join(c for c, _ in pool_skip)))
    for f, src in NB_FX_LOAD.items():  # v56
        if src == "REV":  # v65: Revolution dataRegion.cpk (eigener Pfad, in Connections nicht vorhanden)
            from rev_cpk import extract_bytes
            fx = extract_bytes(os.path.join(REV, "dataRegion.cpk"), [f])[f]
        else:
            fb = CpkBuilder(os.path.join(S4, "patch", "12", src))
            fx = fb.get(f)
            fb.close()
        assert fx and f not in s4files, f
        if f == "data/ui/adv/adv_free_r00.xfbin":
            fx = nb_icon_slow(fx)  # v57
            fx = nb_icon_buddy(fx)  # v66
            print("  Blase: Atlas adv_talkicon ganz mit dem Feld 'zwei Figuren' gefuellt")
            print("  !-Blase %s: Huepfen %dx langsamer" % (NB_ICON_ANM, NB_ICON_SLOW))
        s4files[f] = fx
        print("  Herausforderer-Effekt %s (Storm 4 patch/12/%s, %d Byte)" % (f, src, len(fx)))
    cb.close()
    b.close()
    mob_x, mob_files, mobs = build_mobs()
    if mobs:
        import mob_crowd
        s4files[mob_crowd.OUT_FILE] = mob_x
        s4files.update(mob_files)
    import mob_crowd
    shop_x, shop_files, shop_mobs = build_shop()  # v49: Verkaeuferin im Bandai-Warenhaus
    assert shop_mobs and not (set(shop_files) & set(s4files)), sorted(set(shop_files) & set(s4files))
    s4files[mob_crowd.SHOP_OUT_FILE] = shop_x
    s4files.update(shop_files)
    dst = build_cpk(os.path.join(DATA, "sim", "data2.cpk"), s4files, os.path.join(HERE, "build", PATCH_CPK))
    print("ok", PATCH_CPK, os.path.getsize(dst), "Dateien:", read_back(dst, s4files))
    # v48: Hintergrundmusik in Konoha - Storm-4-adv00 als BGM_adv00 in Connections BGM.acb (tools/bgm_hub.py)
    import bgm_hub
    out[bgm_hub.BGM_REL], bgm_cue = bgm_hub.build(bgm_hub.orig_bgm())
    assert bgm_cue == 217, bgm_cue  # muss zu NH_BGM_CUE in dll/ninjaheroes.c passen
    for rel, data in out.items():
        p = os.path.join(HERE, "build", rel)
        os.makedirs(os.path.dirname(p), exist_ok=True)
        open(p, "wb").write(data)
        print("ok", rel, len(data))
    verify(out)


def verify(out):
    """Neu einlesen und pruefen: Eintraege, Stage, Skripte disassemblierbar."""
    import luadis
    rel = "data/stage/AdvStageInfo.bin.xfbin"
    x = Xfbin.parse(out[rel])
    nb = bin_body(x, out[rel], "advStageInfo")
    assert struct.unpack_from(">I", nb, 0)[0] == len(nb) - 4
    od = read_orig(rel)
    ob = bin_body(Xfbin.parse(od), od, "advStageInfo")
    adv_verify(ob[4:], nb[4:], ADV_NEW, ADV_EXCLUDE)
    have = {e["name"].decode() for e in adv_decode(nb[4:])}
    assert all(st in have for st in STAGES + SHOP_STAGES), STAGES + SHOP_STAGES
    x = Xfbin.parse(out["data/rpg/staParam.xfbin"])
    B = bin_body(x, out["data/rpg/staParam.xfbin"])[4:]
    n = struct.unpack_from("<I", B, 4)[0]

    def s(o):
        return B[o:B.index(b"\0", o)].decode()
    sta_names = set()
    for k in range(n):
        o = 0x10 + k * 0x18
        q = struct.unpack_from("<QQQ", B, o)
        sub = o + 0x10 + q[2]
        a, b = struct.unpack_from("<QQ", B, sub)
        sta_names.add(s(o + q[0]))
        if k >= n - 4:
            print("  staParam", k, s(o + q[0]), s(sub + a), s(sub + 8 + b))
    assert all(sc[0] in sta_names for sc in scenes() + shop_scenes()), "Szene fehlt in staParam"
    x = Xfbin.parse(out["data/adv/param/advStaStageParam.bin.xfbin"])
    B = bin_body(x, out["data/adv/param/advStaStageParam.bin.xfbin"])[4:]
    n = struct.unpack_from("<I", B, 4)[0]
    stage_of = {}
    for k in range(n):
        o = 0x10 + k * 0x30
        q = struct.unpack_from("<6Q", B, o)
        stage_of[s(o + q[0])] = [s(o + 0x10 + 8 * j + q[2 + j]) for j in range(4) if q[2 + j]]
        if k in (0, n - 4, n - 3, n - 2, n - 1):
            print("  advStaStage", k, s(o + q[0]), q[1], stage_of[s(o + q[0])])
    assert all(stage_of[sc[0]] == STAGES for sc in scenes()) and all(stage_of[sc[0]] == SHOP_STAGES for sc in shop_scenes())
    import mob_crowd
    d = out["data/sta/sta_script.xfbin"]
    x = Xfbin.parse(d)
    for name, code, costume, model in scenes() + shop_scenes():
        shop = name.startswith("nh_shop_")
        for suffix in ("", "_l"):
            body = bin_body(x, d, f"{name}{suffix}")
            lua = body[4:]
            assert struct.unpack_from(">I", body, 0)[0] == len(lua)
            r = luadis.Reader(lua)
            f = luadis.read_function(r)
            assert r.p == len(lua)
            ks = {c.decode("latin1") if isinstance(c, bytes) else c for c in f["consts"]}
            if suffix == "_l":
                assert walk_file(code) in ks and (model == code or f"data/spc/{model}bod1.xfbin" in ks), (name, model)
                assert (mob_crowd.SHOP_OUT_FILE in ks) == shop, name
                assert (mob_crowd.OUT_FILE in ks) == (not shop and bool(build_mobs()[2])), name
            else:
                assert ("ccCreateCast" in ks) == bool(costume), name
                assert ("ccSetZRange" in ks) and (("nh_shp_00" in ks) == shop), name
            print(f"  Skript {name}{suffix}: {len(f['code'])} Befehle, {len(f['consts'])} Konstanten")


if __name__ == "__main__":
    main()
