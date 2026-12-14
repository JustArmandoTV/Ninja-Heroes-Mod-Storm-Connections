"""v74: Hub-Bewegungen fuer erwachsene Figuren (Nutzer nach Test v73b: Itachi als Anfuehrer im Hub spielbar,
Entscheidung "Revolution": eigene Animationen jeder Figur aus dem Ninja-Welt-Turnier).

Quelle Storm Revolution data/sim/data.cpk data/rpg/<code>bod1r.xfbin (eigene Knochen der Figur, kein Umbinden):
  stehen  <code>nut0  -> die Pool-Datei data/rpg/<code>bod1r.xfbin (tools/nb_pool.py, schon im Patch-Archiv)
  rennen  <code>run1  -> data/rpg/nh_<code>run.xfbin, Name <code>nhrun0, RUN_SLOW langsamer
  gehen   <code>wlk0  -> data/rpg/nh_<code>wlk.xfbin, Name <code>nhwlk0, WALK_SLOW langsamer;
          ohne wlk0: <code>run1 WALK_FROM_RUN langsamer (Entscheidung "Gehen wo vorhanden, sonst Rennen langsamer")
  sprint  wie die Kinder: Duell-Rennen <code>run1 aus Connections data/spc/<code>bod1c.xfbin, SPRINT_SLOW langsamer
Revolution-Bewegungen laufen in Connections doppelt so schnell (gleiche Erfahrung wie bei den Kindern: WALK_SLOW 2.0).

v78 (Test v77, Itachi "rennt mit Sprint-Animation"): Revolution run1 ist der schnelle Ninja-Lauf, run0 das normale
Rennen (2nrt 17.5 / 24.8 cm je Bild). Rennen jetzt run0; Figuren ohne run0 (43, z. B. Itachi) - Nutzer-Entscheidung
"Revolution-Buergerlauf": Revolution 1cmnrun0_m/_f (data/rpg/1cmnbod1r.xfbin) wie bei den Kindern umgebunden
(kid_motion), Skelett data/spc/1cmnbod1.xfbin laedt dann das Hub-Skript (Hilfsknochen der Quelle). Gehen ohne wlk0 wie
bisher aus dem Rennen (jetzt run0 bzw. Buergerlauf).

v79 (Test v78: "Lauf-Animation bei Erwachsenen zu schnell, eine Geh-Animation gibt es nicht", Entscheidung
"Storm-4-Abenteuer-Gehen"): RUN_SLOW 2.0 -> 2.5 (wie die Kinder v46 -20 %). Gehen in dieser Reihenfolge:
  1. eigenes Revolution-<code>wlk0
  2. eigenes Storm-4-<code>wlk0 (Storm 4 data/sim/data2.cpk data/rpg/<code>bod1r.xfbin)
  3. Storm-4-Abenteuer-Gehen 1cmnwlk0_m/_f (Storm 4 data2.cpk data/rpg/1cmnbod1r.xfbin) umgebunden wie der Buergerlauf
Nicht mehr "Rennen 4x langsamer".

v80 (Test v79, Nutzer: "Laufgeschwindigkeit fuer Erwachsene +25 %, Animation -20 %"): RUN_SLOW 3.125; DLL
FL_ADULT_GAIN 1.3 -> 2.03125 (= 1.3 * 1.25 / 0.8, gleicht den um 20 % kleineren Fussweg aus).
"""
import kid_motion
from xfbin_lib import Xfbin

RUN_SLOW = 3.125  # v80 (Test v79: "Animation um 20 % senken"): 2.5 / 0.8
FEMALE = {"2cyb", "2hnt", "2ino", "2kar", "2knn", "2mkg", "2tnd", "3ksn", "3nyg", "3who"}
WALK_SLOW = 2.0
SPRINT_SLOW = 3.0


def anms_of(data):
    return {c[2] for pg in Xfbin.parse(data).pages for c in pg["chunks"] if c[0] == "nuccChunkAnm"}


def own_copy(src, code, anm, new_name, factor, tag):
    """Teilmenge mit nur `anm` (+ Seite 0), umbenannt (alle Animationen eindeutig), verlangsamt."""
    sub = kid_motion.subset(src, {anm})
    names = {a: (new_name if a == anm else a.replace(code, code + tag, 1)) for a in anms_of(sub)}
    sub = kid_motion.rename_anms(sub, names)
    sub, frames = kid_motion.slow_down(sub, new_name, factor)
    return sub, frames


def ok_refs(data, code, defs):
    try:
        kid_motion.check(data, code, defs)
        return True
    except AssertionError as e:
        a = e.args[0] if e.args else None
        return (isinstance(a, tuple) and len(a) == 3 and a[1] == [] and
                all(cl == code + "bod1" or any(cl == r[2] for r in defs if r[0] == "nuccChunkClump") for cl in a[2]))


def cmn_run(code, cmn, defs, new_name, factor, base="1cmnrun0", src_key="src"):
    """v78: Revolution-Buergerlauf 1cmnrun0_m/_f auf die Figur umbinden (wie Kinder-Gehen in build_hub.py).
    cmn = dict(src=1cmnbod1r.xfbin, skel=data/spc/1cmnbod1.xfbin, own_skel=data/spc/<code>bod1.xfbin, idle=<code>bod1r,
               s4src=Storm-4-1cmnbod1r.xfbin)
    v79: base/src_key waehlbar (Storm-4-Gehen: base "1cmnwlk0", src_key "s4src")"""
    g = base + ("_f" if code in FEMALE else "_m")
    sub = kid_motion.subset(cmn[src_key], {g})
    im = kid_motion.anim_models(cmn["idle"], code + "nut0")
    mm, left = kid_motion.model_map(sub, "1cmn", code, defs, im)
    rf = kid_motion.retarget(sub, "1cmn", code, defs, mm)
    anm = g.replace("1cmn", code + "nh")
    rf, (n_fix, n_bob, _k) = kid_motion.fix_bone_lengths(rf, anm, code, cmn["own_skel"], cmn["skel"], "1cmn")
    assert n_fix > 60 and n_bob >= 3, (code, n_fix, n_bob)
    keys = {k[2]: k for k in defs if k[0] == "nuccChunkModel"}
    rf = kid_motion.add_models(rf, anm, [keys[m] for m in left])
    rf, frames = kid_motion.slow_down(rf, anm, factor)
    rf = kid_motion.rename_anms(rf, {anm: new_name})
    kid_motion.check(rf, code, defs | set(Xfbin.parse(cmn["skel"]).defining_page()))
    y = Xfbin.parse(rf)
    drawn = {n for pg in y.pages for t, p, n in y.page_refs(pg) if t == "nuccChunkModel"}
    assert set(im) <= drawn, (code, sorted(set(im) - drawn))
    return rf, frames, g


def build(code, rev_src, duel_src, defs, foot_speed, cmn=None, s4_src=None):
    """-> (files {pfad: bytes}, motion dict) oder (None, Grund)"""
    have = anms_of(rev_src)
    files = {}
    run = None
    if code + "run0" in have:  # v78: normales Rennen
        try:
            run, run_frames = own_copy(rev_src, code, code + "run0", code + "nhrun0", RUN_SLOW, "nhr")
        except Exception:  # z. B. 2sik: Kurvenformat 16 -> Buergerlauf statt ohne Hub-Szene
            run = None
        if run is not None and not ok_refs(run, code, defs):
            return None, "Rennen nicht aufloesbar"
        rsrc, cmn_used = "run0", False
    if run is not None:
        pass
    elif cmn:  # v78: Buergerlauf (kein run0 oder run0 nicht verarbeitbar)
        run, run_frames, rsrc = cmn_run(code, cmn, defs, code + "nhrun0", RUN_SLOW)
        cmn_used = True
    else:
        return None, "kein %srun0" % code
    walk = None
    walk_cmn = False
    if code + "wlk0" in have:  # 1. eigenes Revolution-Gehen
        try:
            walk, walk_frames = own_copy(rev_src, code, code + "wlk0", code + "nhwlk0", WALK_SLOW, "nhw")
            wsrc = "wlk0"
        except Exception:
            walk = None
        if walk is not None and not ok_refs(walk, code, defs):
            walk = None
    if walk is None and s4_src and code + "wlk0" in anms_of(s4_src):  # 2. eigenes Storm-4-Gehen
        try:
            walk, walk_frames = own_copy(s4_src, code, code + "wlk0", code + "nhwlk0", WALK_SLOW, "nhw")
            wsrc = "S4 wlk0"
        except Exception:
            walk = None
        if walk is not None and not ok_refs(walk, code, defs):
            walk = None
    if walk is None:  # 3. Storm-4-Abenteuer-Gehen umgebunden
        if not cmn or not cmn.get("s4src"):
            return None, "kein Gehen (Storm-4-1cmnbod1r fehlt)"
        walk, walk_frames, g = cmn_run(code, cmn, defs, code + "nhwlk0", WALK_SLOW, "1cmnwlk0", "s4src")
        wsrc = "S4 " + g
        walk_cmn = True
    if code + "run1" not in anms_of(duel_src):
        return None, "kein Duell-%srun1" % code
    spr, spr_frames = own_copy(duel_src, code, code + "run1", code + "nhspr0", SPRINT_SLOW, "nhs")
    files["data/rpg/nh_%srun.xfbin" % code] = run
    files["data/rpg/nh_%swlk.xfbin" % code] = walk
    files["data/rpg/nh_%sspr.xfbin" % code] = spr
    m = dict(run=foot_speed(run, code + "nhrun0"), walk=foot_speed(walk, code + "nhwlk0", th=2.5, median=True),
             duel=foot_speed(duel_src, code + "run1"), spr=spr_frames, run_frames=run_frames, walk_frames=walk_frames,
             wsrc=wsrc, rsrc=rsrc, cmn=cmn_used or walk_cmn)
    if not (3.0 < m["run"] < 40.0 and 0.2 < m["walk"] < 20.0 and 5.0 < m["duel"] < 60.0):
        return None, "Fussweg unplausibel %s" % ({k: round(v, 2) for k, v in m.items() if isinstance(v, float)},)
    return files, m
