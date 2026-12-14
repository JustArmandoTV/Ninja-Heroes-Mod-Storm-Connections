"""Ninja Heroes ins Spiel einspielen / zuruecknehmen.

  python install.py           normale Variante: Daten (build/) + Menue modesel.gfx + DLL
  python install.py test      Testvariante (build_test/): "Geschichte" zeigt Storm-4-Abenteuer (ohne Menue/DLL)
  python install.py logo      nur das Logo (dataRegion.cpk)
  python install.py restore   alles zuruecknehmen (Archive aus *.orig, Original-modesel.gfx, DLL entfernen)

Archive werden mit cpk_patch gepatcht: beim ersten Mal wird <archiv>.orig angelegt, danach wird immer aus der
Sicherung neu gebaut (kein Aufaddieren). Steam "Dateien ueberpruefen" setzt alles zurueck (DLL bleibt liegen).
"""
import os
import shutil
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, r"C:\Users\DEIN_NAME\Desktop\Naruto Storm Impact\tools")
from cpk_patch import patch  # noqa: E402

GAME = r"D:\SteamLibrary\steamapps\common\NARUTO X BORUTO Ultimate Ninja STORM CONNECTIONS"
LAUNCH = os.path.join(GAME, "data", "launch")
TARGETS = {
    "data1.cpk": ["data/stage/modesel_nsa.xfbin", "data/stage/StageInfo.bin.xfbin"],
    "data3.cpk": ["data/ui/max/modesel/modesel00_r01.xfbin"],
}
# Hub (build_hub.py): Szenen-Verzeichnis + Stage-Zuordnung + AdvStageInfo (data1) und Szenen-Skripte (sim/data2) – nur Normalvariante
HUB_DATA1 = ["data/rpg/staParam.xfbin", "data/adv/param/advStaStageParam.bin.xfbin",
             "data/stage/AdvStageInfo.bin.xfbin"]  # + Sammel-Eintraege ganz Konoha (STAGE_NH_KONOHA_B/C)
# v48: Hintergrundmusik (tools/bgm_hub.py): BGM.xfbin mit eingebettetem Storm-4-adv00 (Cue 217); in sound.cpk
# unverschluesselt gespeichert -> ohne Verschluesselung einspielen
SOUND_TARGETS = {"sound.cpk": ["data/sound/Bgm/BGM.xfbin"]}
SIM = os.path.join(GAME, "data", "sim")
SIM_TARGETS = {"data2.cpk": ["data/sta/sta_script.xfbin"]}
# Eigenes Patch-Archiv (neue Dateien, z. B. Storm-4-Konoha-Gebiete); das Spiel bindet data/patch/<101..171>/common.cpk ein
PATCH_REL = os.path.join("data", "patch", "171", "common.cpk")
LOGO_LANGS = ["arae", "chi", "eng", "esmx", "fre", "ger", "idid", "ita", "kokr", "pol", "por", "rus", "spa", "thth",
              "zhcn"]
LOGO_TARGET = {"dataRegion.cpk": [f"data/ui/flash/OTHER/modesel/{l}/modesel_txt_I4.xfbin" for l in LOGO_LANGS]}
GFX_REL = os.path.join("data", "ui", "flash", "OTHER", "modesel", "modesel.gfx")
GFX_BUILD = os.path.join(HERE, "build", "ui", "flash", "OTHER", "modesel", "modesel.gfx")
GFX_ORIG = os.path.join(HERE, "original", "modesel.gfx")
# Minimap (build_map_sm.py): Storm-4-map_sm.gfx, in Connections lose und sonst unbenutzt
MAP_REL = os.path.join("data", "ui", "flash", "OTHER", "map_sm", "map_sm.gfx")
MAP_BUILD = os.path.join(HERE, "build", "ui", "flash", "OTHER", "map_sm", "map_sm.gfx")
MAP_ORIG = os.path.join(HERE, "original", "map_sm.gfx")
ST_REL = os.path.join("data", "ui", "flash", "OTHER", "start_top", "start_top.gfx")
ST_BUILD = os.path.join(HERE, "build", "ui", "flash", "OTHER", "start_top", "start_top.gfx")
ST_ORIG = os.path.join(HERE, "original", "start_top.gfx")
# Item-Liste (build_start_item.py): start_item.gfx mit Import auf Storm-4-xcmn_list (neue Datei xcmn_lis4.gfx)
IT_REL = os.path.join("data", "ui", "flash", "OTHER", "start_item", "start_item.gfx")
IT_BUILD = os.path.join(HERE, "build", "ui", "flash", "OTHER", "start_item", "start_item.gfx")
IT_ORIG = os.path.join(HERE, "original", "start_item.gfx")
LIB4_REL = os.path.join("data", "ui", "flash", "OTHER", "xcmn_list", "xcmn_lis4.gfx")
LIB4_BUILD = os.path.join(HERE, "build", "ui", "flash", "OTHER", "xcmn_list", "xcmn_lis4.gfx")
# v51 Laden (build_shop_gfx.py): Storm-4-shop_cmn/shop_list als NEUE lose Dateien (Connections-Laden bleibt unberuehrt)
SHOP_GFX = [os.path.join("data", "ui", "flash", "OTHER", "shop_cmn", "shop_cm4.gfx"),
            os.path.join("data", "ui", "flash", "OTHER", "shop_list", "shop_lis4.gfx")]
# v52 Ninja-Werkzeuge (build_ning_gfx.py): Storm-4-start_ning mit Importen shop_cm4/duel_ite4 + Storm-4-duel_item,
# beide als NEUE lose Dateien (Connections' duel_item fuer die Kampf-Palette bleibt unberuehrt)
NING_GFX = [os.path.join("data", "ui", "flash", "OTHER", "start_ning", "start_nin4.gfx"),
            os.path.join("data", "ui", "flash", "OTHER", "duel_item", "duel_ite4.gfx")]
# v58 Namensschild des Ninja-Battle-Herausforderers (build_namepl_gfx.py): NEUE lose Datei neben Connections' xcmn_subtitle.gfx
NP_GFX = [os.path.join("data", "ui", "flash", "OTHER", "xcmn_subtitle", "nh_namepl.gfx"),
          os.path.join("data", "ui", "flash", "OTHER", "xcmn_subtitle", "nh_namepl2.gfx"),  # v66: 2. Herausforderer
          os.path.join("data", "ui", "flash", "OTHER", "xcmn_subtitle", "nh_namepl3.gfx"),  # v83: "Suche Gegner"
          *[os.path.join("data", "ui", "flash", "OTHER", "xcmn_subtitle", "nh_nameop%02d.gfx" % k) for k in range(16)],  # v88
          # v64 Kampf-Anzeige Name/Rang/KP (build_gaugenet_gfx.py): NEUE lose Datei neben Connections' gauge_net.gfx
          os.path.join("data", "ui", "flash", "OTHER", "gauge_net", "nh_gaugenet.gfx")]
# v60 Kampfvorgaben (build_duel_terms_gfx.py): Connections-duel_terms.gfx + Online-Rang nh_rank (Import icon_rank_bp)
DT_REL = os.path.join("data", "ui", "flash", "OTHER", "duel_terms", "duel_terms.gfx")
DT_BUILD = os.path.join(HERE, "build", "ui", "flash", "OTHER", "duel_terms", "duel_terms.gfx")
DT_ORIG = os.path.join(HERE, "original", "duel_terms.gfx")
# v69 Werkzeug-Anzahl im Kampf (build_duel_item_gfx.py): Connections-duel_item.gfx + txt_stock (Import xcmn_font)
DI_REL = os.path.join("data", "ui", "flash", "OTHER", "duel_item", "duel_item.gfx")
DI_BUILD = os.path.join(HERE, "build", "ui", "flash", "OTHER", "duel_item", "duel_item.gfx")
DI_ORIG = os.path.join(HERE, "original", "duel_item.gfx")
DLL_BUILD = os.path.join(HERE, "dll", "XInput9_1_0.dll")
DLL_GAME = os.path.join(GAME, "XInput9_1_0.dll")


def patch_archives(src, targets=None, base=LAUNCH, encrypt=True):
    for cpk, names in (targets or TARGETS).items():
        repl = {n: open(os.path.join(src, n), "rb").read() for n in names}
        print(cpk)
        patch(os.path.join(base, cpk), repl, encrypt=encrypt)


def main():
    mode = sys.argv[1] if len(sys.argv) > 1 else "normal"
    gfx_game = os.path.join(GAME, GFX_REL)
    if not os.path.exists(GFX_ORIG):
        os.makedirs(os.path.dirname(GFX_ORIG), exist_ok=True)
        shutil.copy2(gfx_game, GFX_ORIG)

    if mode == "logo":  # nur das Logo (dataRegion.cpk) einspielen
        patch_archives(os.path.join(HERE, "build"), LOGO_TARGET)
        print("fertig: logo")
        return

    if mode == "restore":
        for p in [os.path.join(LAUNCH, c) for c in list(TARGETS) + list(LOGO_TARGET) + list(SOUND_TARGETS)] +                  [os.path.join(SIM, c) for c in SIM_TARGETS]:
            cpk = os.path.basename(p)
            if os.path.exists(p + ".orig"):
                shutil.copyfile(p + ".orig", p)
                print("  wiederhergestellt:", cpk)
        shutil.copyfile(GFX_ORIG, gfx_game)
        print("  wiederhergestellt: modesel.gfx")
        if os.path.exists(MAP_ORIG):
            shutil.copyfile(MAP_ORIG, os.path.join(GAME, MAP_REL))
        if os.path.exists(ST_ORIG):
            shutil.copyfile(ST_ORIG, os.path.join(GAME, ST_REL))
            print("  wiederhergestellt: map_sm.gfx")
        if os.path.exists(IT_ORIG):
            shutil.copyfile(IT_ORIG, os.path.join(GAME, IT_REL))
            print("  wiederhergestellt: start_item.gfx")
        if os.path.exists(DT_ORIG):
            shutil.copyfile(DT_ORIG, os.path.join(GAME, DT_REL))
            print("  wiederhergestellt: duel_terms.gfx")
        if os.path.exists(DI_ORIG):
            shutil.copyfile(DI_ORIG, os.path.join(GAME, DI_REL))
            print("  wiederhergestellt: duel_item.gfx")
        if os.path.exists(os.path.join(GAME, LIB4_REL)):
            os.remove(os.path.join(GAME, LIB4_REL))
            print("  entfernt: xcmn_lis4.gfx")
        for rel in SHOP_GFX + NING_GFX + NP_GFX:
            if os.path.exists(os.path.join(GAME, rel)):
                os.remove(os.path.join(GAME, rel))
                print("  entfernt:", os.path.basename(rel))
        if os.path.exists(os.path.join(GAME, PATCH_REL)):
            os.remove(os.path.join(GAME, PATCH_REL))
            print("  entfernt:", PATCH_REL)
        if os.path.exists(DLL_GAME):
            os.remove(DLL_GAME)
            print("  entfernt: XInput9_1_0.dll")
        return

    if mode == "test":
        patch_archives(os.path.join(HERE, "build_test"))
        shutil.copyfile(GFX_ORIG, gfx_game)
        if os.path.exists(DLL_GAME):
            os.remove(DLL_GAME)
        print("fertig: test")
        return

    normal = {k: list(v) for k, v in TARGETS.items()}
    normal["data1.cpk"] += HUB_DATA1
    patch_archives(os.path.join(HERE, "build"), normal)
    patch_archives(os.path.join(HERE, "build"), SIM_TARGETS, SIM)
    patch_archives(os.path.join(HERE, "build"), LOGO_TARGET)
    patch_archives(os.path.join(HERE, "build"), SOUND_TARGETS, encrypt=False)  # v48: Musik
    os.makedirs(os.path.dirname(os.path.join(GAME, PATCH_REL)), exist_ok=True)
    shutil.copyfile(os.path.join(HERE, "build", PATCH_REL), os.path.join(GAME, PATCH_REL))
    print("  kopiert:", PATCH_REL)
    shutil.copyfile(GFX_BUILD, gfx_game)
    print("  kopiert: modesel.gfx")
    if not os.path.exists(MAP_ORIG):
        shutil.copy2(os.path.join(GAME, MAP_REL), MAP_ORIG)
    shutil.copyfile(MAP_BUILD, os.path.join(GAME, MAP_REL))
    if not os.path.exists(ST_ORIG):
        shutil.copy2(os.path.join(GAME, ST_REL), ST_ORIG)
    shutil.copyfile(ST_BUILD, os.path.join(GAME, ST_REL))
    print("  kopiert: start_top.gfx")
    if not os.path.exists(IT_ORIG):
        shutil.copy2(os.path.join(GAME, IT_REL), IT_ORIG)
    shutil.copyfile(IT_BUILD, os.path.join(GAME, IT_REL))
    shutil.copyfile(LIB4_BUILD, os.path.join(GAME, LIB4_REL))
    print("  kopiert: start_item.gfx, xcmn_lis4.gfx")
    for rel in SHOP_GFX:
        shutil.copyfile(os.path.join(HERE, "build", rel[len("data") + 1:]), os.path.join(GAME, rel))
    print("  kopiert: shop_cm4.gfx, shop_lis4.gfx")
    for rel in NING_GFX:
        shutil.copyfile(os.path.join(HERE, "build", rel[len("data") + 1:]), os.path.join(GAME, rel))
    print("  kopiert: start_nin4.gfx, duel_ite4.gfx")
    for rel in NP_GFX:
        shutil.copyfile(os.path.join(HERE, "build", rel[len("data") + 1:]), os.path.join(GAME, rel))
    print("  kopiert: nh_namepl.gfx, nh_namepl2.gfx, nh_namepl3.gfx, nh_nameop00..15.gfx, nh_gaugenet.gfx")
    if not os.path.exists(DT_ORIG):
        shutil.copy2(os.path.join(GAME, DT_REL), DT_ORIG)
    shutil.copyfile(DT_BUILD, os.path.join(GAME, DT_REL))
    print("  kopiert: duel_terms.gfx")
    if not os.path.exists(DI_ORIG):
        shutil.copy2(os.path.join(GAME, DI_REL), DI_ORIG)
    shutil.copyfile(DI_BUILD, os.path.join(GAME, DI_REL))
    print("  kopiert: duel_item.gfx")
    print("  kopiert: map_sm.gfx")
    shutil.copyfile(DLL_BUILD, DLL_GAME)
    print("  kopiert: XInput9_1_0.dll")
    print("fertig: normal")


if __name__ == "__main__":
    main()
