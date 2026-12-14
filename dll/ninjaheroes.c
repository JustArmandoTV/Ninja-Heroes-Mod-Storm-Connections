/*
 * Ninja Heroes – Mod-DLL fuer NSUNSC.exe (Storm Connections, 64-bit).
 *
 * Wird als Ersatz fuer XInput9_1_0.dll neben die EXE gelegt (leitet XInput an die echte System-DLL weiter).
 * Beim Laden (vor dem Spielstart) werden nur spieleigene Tabellen erweitert; es wird kein eigener Code
 * im Spielablauf ausgefuehrt ausser einer kleinen Umrechnung im Flash-Rueckruf:
 *
 *   1. Moduswahl-Hintergruende: Stage-Tabelle (Modus -> Stage-Hash) um Modus 5 = STAGE_MODESEL_ADV erweitert,
 *      Anzahl 5 -> 6 (damit wird die Storm-4-Abenteuer-Stage wie die anderen vorgeladen).
 *   2. Naruto/Kamera-Animationen: neue Namenstabelle (6 Modi x ent/in/loop/out), die 6 lea-Befehle der EXE
 *      zeigen darauf. Modus 5 = modesel_adv00_{ent,in,loop,out}00 (aus Storm 4, liegt in modesel00_r01.xfbin).
 *   3. Flash-Rueckruf SetSelectModeBack: Flash meldet "Ninja Heroes" als 20 -> DLL macht daraus Hintergrund 5.
 *   4. Ninja-Heroes-Auswahl (v6, nativer Weg): OK -> Freier-Kampf-Szene 0x3 (BattleModeSelect) wird normal
 *      gestapelt (sie liefert Hintergrund-UI und 3D-Modell), ihr Menue wird wie im nativen Netzwerk-Fall (0x6d)
 *      uebersprungen, die Unterszene 0x175 wird zu 0x149 AdvCharacterSelect (nur Kinder). Nach Bestaetigen/
 *      Abbrechen kehrt 0x149 nativ zu 0x3 zurueck; die DLL sichert die Wahl und geht nativ ins Hauptmenue zurueck.
 *
 * Szenen-Manager = Stapel: 0x109e840 PUSH (eine Ebene tiefer), 0x109d460 ERSETZEN, 0x109e640 POP bis Szene X.
 * Protokoll: ninjaheroes.log neben der EXE. Passt eine Stelle nicht zur EXE-Version, wird NICHTS gepatcht.
 */
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdarg.h>
#include <math.h>

/* ---- Adressen (RVA) in NSUNSC.exe ---- */
#define RVA_STAGE_TABLE    0x200fd80 /* u32[5] Stage-Hashes: HIS, STR, BAT, NET, COL; danach 12 Byte Luecke */
#define RVA_MODE_COUNT     0x200fbf4 /* int = 5 */
#define RVA_ANIM_TABLE     0x1882b10 /* char[5][4][0x80] Animationsnamen */
#define RVA_FLASH_CALLBACK 0x782030  /* (self, args): args+0x30 = Rueckruf-Nr., [args+0x20]+0x20 = Wert */

#define NH_FLASH_VALUE 20 /* m_select von "Ninja Heroes" im Flash */
#define NH_BG_MODE     5  /* Hintergrund-Index in der EXE */
#define MODE_COUNT_NEW 6

static const uint32_t STAGE_HASHES[5] = {0x648e062a, 0x7c4d7a68, 0xfdf5284b, 0xb176dfc6, 0xf9aa4ef0};
#define STAGE_HASH_ADV 0x612306d9 /* CRC-32/BZIP2("STAGE_MODESEL_ADV") */

/* lea rbx, [r15 + disp32]  (r15 = Image-Basis) */
static const uint32_t ANIM_LEA_SITES[6] = {0x5619b2, 0x5619d7, 0x5619e0, 0x5619ec, 0x560c43, 0x560d9b};
/* Phase 0 = Bestaetigungs-Animation (Szenenwechsel erst nach ihrem Ende, Fertig-Bit 0x560c08 nur ohne Schleife).
   v26 out00 war falsch: in Storm 4 ist out00 (110 Bilder) eine SCHLEIFE (Anm-Kopf loop=1, Pose Arme hinter dem Kopf)
   -> nie fertig, Hauptmenue haengt. Storm-4-adv00: ent00 20 / loop00 15 ohne Schleife, in00/out00 Schleifen.
   v28: loop00 (15 Bilder, keine Schleife) = Reaktion auf die Bestaetigung */
static const char *const NH_ANIMS[4] = {"modesel_adv00_loop00", "modesel_adv00_in00",
                                         "modesel_adv00_loop00", "modesel_adv00_out00"};
static const uint8_t ORIG_FLASH_CALLBACK[7] = {0x48, 0x8b, 0x42, 0x30, 0x4c, 0x8b, 0xc2};

/* Szenen-Manager [0x2335cd8] = Stapel (mgr+0x50 + i*8, oberste Ebene mgr+0x40): (mgr, szenenID) */
#define RVA_SCENE_MGR_PTR  0x2335cd8
#define RVA_SCENE_CHANGE   0x109e840 /* PUSH: neue Szene eine Ebene tiefer (Auftrag Typ 1) */
#define RVA_SCENE_PUSH     0x109d460 /* ERSETZEN der obersten Szene (Typ 5) */
#define RVA_SCENE_BACK     0x109e640 /* POP bis Szene X (Typ 3) */
#define RVA_SCENE_IN_STACK 0x109e300 /* != 0, wenn Szene X im Stapel liegt */
static const uint8_t ORIG_SCENE_5[5] = {0x48, 0x89, 0x5c, 0x24, 0x10};   /* mov [rsp+0x10], rbx */
static const uint8_t ORIG_SCENE_BACK[5] = {0x40, 0x53, 0x55, 0x56, 0x57}; /* push rbx, rbp, rsi, rdi */

typedef DWORD(WINAPI *XInputFn)(DWORD, void *);
static XInputFn p_get_state, p_set_state;
static volatile LONG g_xinput_loaded;
static uint8_t *g_base;
static FILE *g_log;

static void mlog(const char *fmt, ...) {
    if (!g_log) return;
    SYSTEMTIME t;
    GetLocalTime(&t);
    fprintf(g_log, "[%02d:%02d:%02d] ", t.wHour, t.wMinute, t.wSecond);
    va_list ap;
    va_start(ap, fmt);
    vfprintf(g_log, fmt, ap);
    va_end(ap);
    fputc('\n', g_log);
    fflush(g_log);
}

/* ---- XInput weiterleiten ---- */
static void load_real_xinput(void) {
    if (InterlockedExchange(&g_xinput_loaded, 1)) return;
    wchar_t path[MAX_PATH];
    GetSystemDirectoryW(path, MAX_PATH);
    wcscat(path, L"\\XInput9_1_0.dll");
    HMODULE real = LoadLibraryW(path);
    if (!real) {
        mlog("echte XInput9_1_0.dll nicht gefunden");
        return;
    }
    p_set_state = (XInputFn)GetProcAddress(real, "XInputSetState");
    p_get_state = (XInputFn)GetProcAddress(real, "XInputGetState");
}

__declspec(dllexport) DWORD WINAPI XInputGetState(DWORD user, void *state) {
    if (!p_get_state) load_real_xinput();
    return p_get_state ? p_get_state(user, state) : ERROR_DEVICE_NOT_CONNECTED;
}

__declspec(dllexport) DWORD WINAPI XInputSetState(DWORD user, void *vibration) {
    if (!p_set_state) load_real_xinput();
    return p_set_state ? p_set_state(user, vibration) : ERROR_DEVICE_NOT_CONNECTED;
}

/* v68 Menue-Tasten (Test v67: Controller im Hauptmenue verzoegert, mehrmals druecken): Menues (start_top, Item-Liste,
   Werkzeuge, Laden) lesen Tasten per ExternalInterface GetPadPress (0x77f570) / GetPadRepeat (0x77f5d0) =
   Eingabe-Objekt [[0x2335d38]+0x1a8] vtable +0x28 / +0x38 (gedrueckt in DIESEM Spielbild). Die Flash-Filme laufen mit
   30 Bildern/s, das Spiel mit 60 -> jeder zweite kurze Druck faellt zwischen zwei Abfragen. Abhilfe nur bei offenem
   Ninja-Heroes-Menue: je Spielbild Tasten sammeln, die Abfrage bekommt alles seit der letzten Abfrage. Eintraege in der
   ExternalInterface-Tabelle (0x21beef0 / 0x21bef08, Daten) werden auf eigene Funktionen gestellt, sonst unveraendert. */
#define RVA_PAD_PRESS_FN  0x77f570
#define RVA_PAD_REPEAT_FN 0x77f5d0
#define RVA_PAD_PRESS_TAB 0x21beef0
#define RVA_PAD_REPEAT_TAB 0x21bef08
#define RVA_UI_ROOT_MGR   0x2335d38
/* v79 Nutzer (Test v78): "manchmal zweimal bestaetigt, manchmal gar nicht, manchmal zu schnell". v68/v78-Sammeln gab
   einen Druck doppelt, wenn Flash im selben Spielbild VOR unserem Bild-Haken abfragte (Flash bekam ihn nativ, der
   Haken legte ihn danach nochmal in den Speicher). Jetzt:
   - je Abfrage-Runde (alle Abfragen zwischen zwei pl_frame) EINE Antwort = native Bits | gespeicherte Bits; Speicher
     danach leer; weitere Abfragen derselben Runde bekommen dieselbe Antwort;
   - pl_frame legt nur Bits in den Speicher, die eine Abfrage in diesem Spielbild nicht schon nativ bekommen hat.
   So kommt jeder Druck/Wiederholungs-Impuls genau einmal an, auch wenn Flash (30 B/s) ein Spielbild auslaesst. */
static struct {
    int on, hooked, asked[2];      /* asked: in dieser Runde schon abgefragt */
    uint32_t keep[2], ans[2], nat[2]; /* Speicher, Antwort der Runde, davon nativ */
    unsigned pad_n, given_n, dup_n;    /* Diagnose je Menue-Sitzung */
} g_pl;
#define PL_DISABLED 0
static void *pl_pad(void) {
    uint8_t *m = *(uint8_t **)(g_base + RVA_UI_ROOT_MGR);
    return m ? *(void **)(m + 0x1a8) : NULL;
}
static unsigned pl_bits(uint32_t v) { unsigned n = 0; while (v) { n += v & 1; v >>= 1; } return n; }
static void pl_handler(int k, void *a, uint8_t *r) {
    ((void (*)(void *, void *))(g_base + (k ? RVA_PAD_REPEAT_FN : RVA_PAD_PRESS_FN)))(a, r);
    if (!g_pl.on || !r) return;
    uint32_t *v = (uint32_t *)(r + 0x20);
    if (!g_pl.asked[k]) {
        g_pl.nat[k] = *v;
        g_pl.ans[k] = *v | g_pl.keep[k];
        if (!k) g_pl.given_n += pl_bits(g_pl.ans[k]);
        g_pl.keep[k] = 0;
        g_pl.asked[k] = 1;
    }
    *v = g_pl.ans[k];
}
static void pl_press(void *a, uint8_t *r) { pl_handler(0, a, r); }
static void pl_repeat(void *a, uint8_t *r) { pl_handler(1, a, r); }
/* je Spielbild: on = Ninja-Heroes-Menue offen */
static void pl_frame(int on) {
    if (PL_DISABLED) return;
    if (!g_pl.hooked) {
        void **t0 = (void **)(g_base + RVA_PAD_PRESS_TAB), **t1 = (void **)(g_base + RVA_PAD_REPEAT_TAB);
        if (*t0 == (void *)(g_base + RVA_PAD_PRESS_FN) && *t1 == (void *)(g_base + RVA_PAD_REPEAT_FN)) {
            *t0 = (void *)pl_press; *t1 = (void *)pl_repeat;
            g_pl.hooked = 1;
            mlog("Menue-Tasten: GetPadPress/GetPadRepeat je Druck genau einmal (v79)");
        } else if (!*t0 || !*t1) {
            return; /* v78: Tabelle noch leer - naechstes Bild nochmal */
        } else {
            g_pl.hooked = 2;
            mlog("Menue-Tasten: ExternalInterface-Tabelle passt nicht (%p/%p) - aus", *t0, *t1);
        }
    }
    if (g_pl.hooked != 1) return;
    if (!on) {
        if (g_pl.on) mlog("Menue-Tasten: Sitzung zu - Druecke Pad %u, an Flash %u, Doppel verhindert %u", g_pl.pad_n, g_pl.given_n, g_pl.dup_n);
        memset(&g_pl, 0, sizeof g_pl);
        g_pl.hooked = 1;
        return;
    }
    g_pl.on = 1;
    void *pad = pl_pad();
    for (int k = 0; k < 2; k++) {
        uint32_t now = pad ? ((uint32_t (*)(void *))(*(void ***)pad)[k ? 7 : 5])(pad) : 0;
        if (!k) g_pl.pad_n += pl_bits(now);
        if (g_pl.asked[k]) { /* Abfrage in diesem Spielbild vor dem Haken: was nativ kam, nicht nochmal */
            if (!k) g_pl.dup_n += pl_bits(now & g_pl.nat[k]);
            now &= ~g_pl.nat[k];
        }
        g_pl.keep[k] |= now;
        g_pl.asked[k] = 0;
    }
}

/* ---- Ninja-Heroes-Ablauf (nativ ueber die Freier-Kampf-Szene) ----
   ARMED   : OK auf Ninja Heroes (Flash meldet 20, EXE bekommt Modus 2 -> PUSH 0x3 nach der Bestaetigungs-Animation)
   BMS     : 0x3 BattleModeSelect laeuft (Hintergrund 5 bleibt, Menue wird uebersprungen)
   CHARSEL : 0x149 AdvCharacterSelect liegt auf 0x3 (Kinder-Roster + Eigenschaften aktiv) */
#define SCENE_GAME_MODE_SELECT   0x007 /* ccSceneGameModeSelect (Hauptmenue) */
#define SCENE_BATTLE_MODE_SELECT 0x003 /* ccSceneBattleModeSelect (Ziel von "Freier Kampf") */
#define SCENE_FREE_BATTLE_ROOT   0x175 /* Unterszenen, die 0x3 im direkten Weg anfordert (Load-Verlassen 0x876e50) */
#define SCENE_PRACTICE_ROOT      0x18b
#define NH_SCENE_CHARSEL         0x149 /* ccSceneAdvCharacterSelect */
#define SCENE_EPISODE_BOARD_ROOT 0x163 /* Ziel von Modus 1 (Besondere Geschichte) im Hauptmenue-FadeOut 0x891852 */
#define NH_MENU_MODE             1     /* Hauptmenue-Modus, den die EXE fuer Ninja Heroes bekommt */
enum { NH_OFF = 0, NH_ARMED, NH_BMS, NH_CHARSEL, NH_DEMO, NH_DEMO_LOAD, NH_BATTLE, NH_TEAM };
static const char *const NH_STAGE_NAMES[8] = {"aus", "bestaetigt", "Freier-Kampf-Umgebung", "Auswahl", "Hub-Szene",
                                              "Hub-Dateien laden", "Ninja-Battle-Kampf", "Team-Formation"};
static void tf_go(void);   /* v72 */
static void op_go(void);   /* v75 */
static int op_start(void *mgr); /* v75 */
static void op_update(void *mgr); /* v75c */
static struct { uint8_t *card; int mode; int frames; int last; } g_op; /* v75c: mode 1 Ansicht, 2 Bearbeiten */
static void op_after(void); /* v75 */
static void tf_abort(void); /* v72 */
static int tf_start(void *mgr);
static void tf_back_to_hub(void);
static struct { int pending; int pushed; int kind; } g_tf; /* v75: kind 0 Team-Formation, 1 Online Profil */
static volatile int g_nh_stage;
static volatile int32_t g_nh_keep_bg; /* != 0: 0x3 darf den Hintergrund nicht auf Freier Kampf (2) umstellen */
/* v49: Gebiete der Hub-Szene (Konoha / Bandai-Warenhaus sa70g). Tuer betreten -> ausblenden -> 0x14a End (schliesst
   sich selbst) -> 0x3 Betreten -> 0x3 Update startet die Szene des anderen Gebiets (Lade-Symbol, 0x153 laedt die Stage) */
enum { AREA_KONOHA = 0, AREA_SHOP = 1 };
static int g_area;           /* Gebiet der laufenden Hub-Szene */
static void op_np_request(void); /* v88: nh_online.h */
static void op_scene_reset(void);
static int g_area_next = -1; /* Tuer betreten: Ziel-Gebiet (Wechsel, sobald sich 0x14a schliesst) */
static int g_area_door;      /* 1: Szene beginnt an einer Tuer -> DLL stellt Figur/Kamera schon beim Einblenden */
static int g_area_push;      /* 0x3 Update: Szene des neuen Gebiets starten */
/* v54: Ninja Battles Schritt 1 (Herausforderer + Kampf + Rueckkehr, Ablauf bei nb_step weiter unten) */
static struct {
    int state;                  /* NB_IDLE / NB_ASK (Ja/Nein offen) / NB_GO (Hub endet fuer den Kampf) */
    int pending;                /* 1 Hub-Szene endet, 2 0x3 Update startet den Kampf, 3 Kampf angefordert */
    int fought;                 /* 1: Herausforderer ist nach dem Kampf weg (bis der Hub neu startet) */
    int resume;                 /* 1: naechste Konoha-Szene beginnt an der gemerkten Stelle */
    int prev_a;
    int slot;                     /* v64: angesprochener Platz in g_nbs */
    int kp;                       /* v64: Kampfpunkte des Herausforderers */
    uint8_t *dlg;
    float x, y, z, yaw, cam_yaw;  /* gemerkte Stelle des Spielers */
    float cx, cy, cz, cyaw;       /* Herausforderer */
    uint8_t *surv;                /* v55: waehrend des Kampfs ausgeblendeter ccSurvivalManager */
    int name;                     /* v60: Spielername (Index in nh_names), beim Erscheinen gewuerfelt */
    int rank;                     /* v60: Online-Rang 1..40 (10 Connections-Raenge x 4 Stufen), beim Erscheinen gewuerfelt */
    int terms;                    /* v60: 1 = Kampf angefordert -> Kampfvorgaben-Bildschirm mit eigenen Angaben */
    int pick;                     /* v61: Pool-Figur + 1 (0 = noch nicht gewuerfelt) */
    char code[8], file[48], chunk[16], idle[48], anm[16]; /* v61: Kuerzel/Dateien der gewuerfelten Figur */
    int eat;                      /* v68: vor dem Kampf gegessene Items (Bits in NB_EAT) */
    int eat_done;                 /* v68: Zustaende im Kampf angelegt */
} g_nb;
#include "nh_names_gen.h" /* v58: 200 Spielernamen (tools/gen_player_names.py) */
static int g_nb_fin_hooked;       /* v55: Haken vor dem 0x3-Abbau gesetzt (sonst nichts ausblenden) */
static void nbs_reset_all(const char *why); /* v64 */
static void nh_area_reset(void) {
    g_area = AREA_KONOHA; g_area_next = -1; g_area_door = 0; g_area_push = 0;
    memset(&g_nb, 0, sizeof g_nb); /* v54: neuer Hub-Besuch -> Herausforderer wieder da */
    nbs_reset_all("neuer Hub-Besuch"); /* v64 */
}
static void nb_free_ui(void);
static void np_free(void); /* v58 */
static void nb_abort(void);
static int nb_battle_start(void *mgr);
static void nb_props_remove(void);
/* Haus-Bibliothek fuer Platzhalter-Haeuser (0x1df5c0, Tabelle 0x17b4020): fest R2B "data/stage/sa82z.xfbin"/"sa82z".
   Waehrend des Hubs auf die Storm-4-Bibliothek sa70z umbiegen (Hausname = Kuerzel + "_houseNN"), danach zurueck. */
#define RVA_HOUSE_LIB_TABLE 0x17b4020
static void write_code(uint8_t *dst, const void *src, size_t n);
static void nh_house_lib(int on) {
    static const char path[] = "data/stage/sa70z.xfbin", tag[] = "sa70z";
    static int active;
    uint64_t *t = (uint64_t *)(g_base + RVA_HOUSE_LIB_TABLE);
    uint64_t orig[2] = {(uint64_t)(g_base + 0x17b4070), (uint64_t)(g_base + 0x17b4088)};
    uint64_t mine[2] = {(uint64_t)path, (uint64_t)tag};
    if (on == active) return;
    if (memcmp(t, on ? orig : mine, 16) != 0) { mlog("Haus-Bibliothek: Tabelle unerwartet, nicht geaendert"); return; }
    write_code((uint8_t *)t, on ? mine : orig, 16);
    active = on;
    mlog("Haus-Bibliothek -> %s", on ? "sa70z (Storm-4-Konoha)" : "sa82z (Original)");
}
/* Diagnose fehlende Gebaeude: 0xa80df0(this, info) legt je Platzhalter-Haus eine Instanz an. Waehrend des Hubs
   werden die Texte/Zahlen der Info protokolliert (nur lesbare Zeiger, hoechstens 1500 Eintraege). */
static const char *nh_safe_str(uint64_t v) {
    MEMORY_BASIC_INFORMATION mi;
    if (v < 0x10000 || v >= 0x7fffffffffffULL || !VirtualQuery((void *)v, &mi, sizeof mi)) return NULL;
    if (mi.State != MEM_COMMIT || (mi.Protect & (PAGE_NOACCESS | PAGE_GUARD))) return NULL;
    const unsigned char *c = (const unsigned char *)v;
    size_t room = (size_t)((uint8_t *)mi.BaseAddress + mi.RegionSize - (uint8_t *)c);
    for (size_t i = 0; i < 64 && i < room; i++) {
        if (!c[i]) return i >= 3 ? (const char *)c : NULL;
        if (c[i] < 0x20 || c[i] > 0x7e) return NULL;
    }
    return NULL;
}
static void nh_diag_house(void *self, uint8_t *info, void *r8, void *ret) {
    static volatile LONG n;
    (void)self; (void)r8; (void)ret;
    if (!g_nh_stage || !info || InterlockedIncrement(&n) > 1500) return;
    char line[512];
    int o = sprintf(line, "Haus %ld:", n);
    for (int off = 0; off < 0x40 && o < 440; off += 8) {
        uint64_t v = *(uint64_t *)(info + off);
        const char *t = nh_safe_str(v);
        if (t) o += sprintf(line + o, " +%02x=\"%.40s\"", off, t);
    }
    float *f = (float *)(info + 0x40);
    sprintf(line + o, " f40..: %.0f %.0f %.0f %.0f %.0f %.0f | b8=%d 34=%d", f[0], f[1], f[2], f[3], f[4], f[5],
            *(int *)(info + 0xb8), *(int *)(info + 0x34));
    mlog("%s", line);
}

/* v27 Fortfahren / Neu anfangen (natives Ja/Nein-Fenster im Hauptmenue, siehe nh_menu_decide) */
static volatile int g_nh_continue;  /* 1: gespeicherte Figur, keine Auswahl */
static volatile int g_nh_cont_hub;  /* 1: 0x3 bleibt in Load, Hub laeuft ueber 0x3-Update (Load-Steuerung aus) */
static volatile int g_nh_ask_done;  /* Abfrage fuer diese Bestaetigung erledigt */
static volatile int g_nh_reset_pending; /* v44: Neues Spiel bestaetigt -> Fortschritt bei bestaetigter Figur loeschen */
static int g_nh_saved_choice;
static int g_nh_saved_costume; /* v46: Kostuem der gespeicherten Figur (Zeile "kostuem=") */
static int g_nh_sel_costume;   /* v46: Kostuem aus der Auswahl (BattleSelectParam +0xF4) */
static void nh_hub_ui_free(void);
static void nh_set_stage(int s) {
    if ((s == NH_OFF || s == NH_ARMED) && g_nh_stage == NH_BATTLE) nb_abort(); /* v54: Kampf endete nicht ueber 0x3 */
    if ((s == NH_OFF || s == NH_ARMED) && g_nh_stage == NH_TEAM) tf_abort();  /* v72: Auswahl endete nicht ueber 0x3 */
    if (s == NH_ARMED) { g_nh_continue = 0; g_nh_ask_done = 0; g_nh_reset_pending = 0; }
    if (s == NH_OFF) { nh_hub_ui_free(); nh_area_reset(); } /* v33: Minimap/Startmenue auf JEDEM Weg aus dem Hub entfernen */
    if (s == NH_DEMO) nh_house_lib(1);
    else if (s == NH_OFF) nh_house_lib(0);
    g_nh_stage = s;
    g_nh_keep_bg = (s >= NH_BMS);
    mlog("Ninja Heroes: Zustand -> %s", NH_STAGE_NAMES[s]);
}
static int safe_read(const void *src, void *dst, size_t n);

/* ---- Flash-Rueckruf: SetSelectModeBack(20) -> 5, GetSelectMode 5 -> 20; alle Rueckrufe protokollieren ----
   Rueckruf-Objekt (self): +0x10 SelectMode, +0x14 SelectModeBack. Beim (Wieder-)Aufbau des Hauptmenues setzt die
   EXE beide auf den gespeicherten Hintergrund-Index (0x7822a0) -> nach Ninja Heroes 5. 5 gibt es nativ nicht
   (nur 0..4), der Flash kennt Ninja Heroes als 20 -> GetSelectMode liefert dann 20 (Cursor wieder auf NH). */
static const char *const FLASH_CB_NAMES[8] = {"GetSelectMode", "SetSelectMode", "SetSelectModeBack", "?3",
                                              "SetEnterSelect", "SetClosed", "SetOpened", "SetStartClose"};
void nh_flash_callback(void *self, uint8_t *args, void *unused, void *ret) {
    (void)unused;
    if (!args) return;
    uint64_t id = *(uint64_t *)(args + 0x30);
    uint8_t *val = *(uint8_t **)(args + 0x20);
    int v = (val && id != 0) ? *(int32_t *)(val + 0x20) : -1;
    if (id != 0) mlog("Flash  %-17s %d   (von exe+%llx)", id < 8 ? FLASH_CB_NAMES[id] : "?", v,
                      (unsigned long long)((uint8_t *)ret - g_base));
    if (id == 0 && self) { /* GetSelectMode */
        int32_t *sel = (int32_t *)((uint8_t *)self + 0x10);
        mlog("Flash  GetSelectMode     -> %d", *sel);
        if (*sel == NH_BG_MODE) {
            *sel = NH_FLASH_VALUE;
            mlog("Ninja Heroes: Hauptmenue-Cursor wieder auf Ninja Heroes (5 -> %d)", NH_FLASH_VALUE);
        }
    }
    if (id == 2 && val && *(int32_t *)(val + 0x20) == NH_FLASH_VALUE) {
        *(int32_t *)(val + 0x20) = NH_BG_MODE;
    }
    if (id == 1 && val) { /* SetSelectMode */
        if (*(int32_t *)(val + 0x20) == NH_FLASH_VALUE) {
            /* Ninja Heroes bestaetigt: Bestaetigungs-Animation laeuft mit Hintergrund 5 (SelectModeBack).
               Hauptmenue-Weg wie Besondere Geschichte (Modus 1): Decide -> FadeOut (Abblenden 3000, Buehne
               entladen 0x79a850) -> PUSH 0x163, den die DLL zu 0x3 macht. Modus 2 (Freier Kampf) entlaedt nicht. */
            *(int32_t *)(val + 0x20) = NH_MENU_MODE;
            nh_set_stage(NH_ARMED);
        } else if (g_nh_stage == NH_ARMED || g_nh_stage == NH_BATTLE) {
            nh_set_stage(NH_OFF);
        }
    }
}

/* ---- Szenenwechsel protokollieren (Mess-Version) ---- */
#include "scene_names.h"
static const char *scene_name(int id) {
    for (size_t i = 0; i < SCENE_NAME_COUNT; i++)
        if (SCENE_NAMES[i].id == id) return SCENE_NAMES[i].name;
    return "?";
}
/* ---- Eigenschaften (Property-Store [0x2335ce8]) als Speicherabzug sichern (Mess-Version) ---- */
#define RVA_PROP_STORE  0x2335ce8
#define RVA_PROP_LOOKUP 0x10b0130 /* (store, name) -> Knoten; [Knoten+8] Halter; [Halter+0x10] Objekt */
typedef uint8_t *(*PropLookupFn)(void *store, const char *name);

static int safe_read(const void *src, void *dst, size_t n) {
    SIZE_T got = 0;
    return ReadProcessMemory(GetCurrentProcess(), src, dst, n, &got) && got == n;
}

static void dump_prop(const char *prop, const char *tag) {
    void *store = *(void **)(g_base + RVA_PROP_STORE);
    if (!store) { mlog("  Abzug %s: kein Property-Store", prop); return; }
    uint8_t *node = ((PropLookupFn)(g_base + RVA_PROP_LOOKUP))(store, prop);
    uint8_t *holder = NULL, *obj = NULL;
    if (!node || !safe_read(node + 8, &holder, 8) || !holder || !safe_read(holder + 0x10, &obj, 8) || !obj) {
        mlog("  Abzug %s: nicht vorhanden", prop);
        return;
    }
    static uint8_t buf[0x1000];
    size_t n = 0;
    while (n < sizeof buf && safe_read(obj + n, buf + n, 0x100)) n += 0x100;
    char path[MAX_PATH];
    GetModuleFileNameA(NULL, path, MAX_PATH);
    char *slash = strrchr(path, '\\');
    static int counter;
    if (slash) sprintf(slash + 1, "nh_abzug_%02d_%s_%s.bin", ++counter, tag, prop);
    FILE *f = fopen(path, "wb");
    if (f) { fwrite(buf, 1, n, f); fclose(f); }
    mlog("  Abzug %s: Objekt %p, %zu Bytes -> %s", prop, obj, n, slash ? slash + 1 : "?");
}

static void dump_battle_params(const char *tag) {
    dump_prop("BattleSelectParam", tag);
    dump_prop("advBtlSelParam", tag);
}

/* ---- Ninja Heroes: Roster-Filter (nur Kinder) ----
   ccCharacterSelectParamManager = [0x21d7538] (ccGame 0x21d0880 + 0x6cb8). Hauptvektor <Eintrag*> bei +0x30/+0x38/+0x40.
   Eintrag (0x140): +0x00 char* "Kuerzel+Kostuem", +0x08 Seite, +0x0C Platz, +0x10 Kostuem-Nr.
   Die Auswahl fragt Eintraege ueber 0x529400(Verwalter, Seite, Platz, Kostuem) aus dem Hauptvektor ab. */
#define RVA_SELPARAM_MGR  0x21d7538
#define KID_PAGE 5
#define ENTRY_SIZE 0x140
static uint8_t g_kid_copies[64][ENTRY_SIZE]; /* bleiben dauerhaft gueltig */
static uint8_t *g_kid_ptrs[64];
static uint8_t *g_saved_vec[3];
/* v79 (Log 19:48: Team-Formation lieferte 5mdr/8ssf/9dlt - nicht erwacht, nicht im Roster): die Zufallswahl 0x5294d0
   nimmt bei [mgr+0xd8] == 1 die zweite, ungefilterte Liste (Vektor mgr+0x48, Daten +0x60/+0x68) statt des
   Hauptvektors. Solange unser Roster gilt: +0xd8 = 0 (Zufall aus dem gefilterten Hauptvektor), danach zurueck. */
static int g_saved_rand = -1;
static void roster_rand_lock(uint8_t *mgr) {
    if (g_saved_rand < 0) { g_saved_rand = *(int32_t *)(mgr + 0xd8); *(int32_t *)(mgr + 0xd8) = 0; }
}
static int g_roster_swapped;

static int nh_install_kid_roster(void) {
    uint8_t *mgr = *(uint8_t **)(g_base + RVA_SELPARAM_MGR);
    if (!mgr) { mlog("Ninja Heroes: kein Auswahl-Verwalter"); return 0; }
    uint8_t **b = *(uint8_t ***)(mgr + 0x30), **e = *(uint8_t ***)(mgr + 0x38);
    int n = 0;
    for (uint8_t **p = b; p < e && n < 64; p++) {
        uint8_t *ent = *p;
        if (!ent || *(int *)(ent + 8) != KID_PAGE) continue;
        const char *code = *(const char **)ent;
        if (code && (!strncmp(code, "1zbz", 4) || !strncmp(code, "1hak", 4))) continue; /* Zabuza/Haku ausgeblendet */
        memcpy(g_kid_copies[n], ent, ENTRY_SIZE);
        *(int *)(g_kid_copies[n] + 8) = 0; /* Seite 0 */
        g_kid_ptrs[n] = g_kid_copies[n];
        mlog("  Kind %2d: %-8s Platz %d Kostuem %d", n, code ? code : "?", *(int *)(ent + 0xc), *(int *)(ent + 0x10));
        n++;
    }
    if (n == 0) { mlog("Ninja Heroes: keine Kinder-Eintraege gefunden"); return 0; }
    memcpy(g_saved_vec, mgr + 0x30, sizeof g_saved_vec);
    roster_rand_lock(mgr);
    uint8_t **nb = g_kid_ptrs, **ne = g_kid_ptrs + n;
    memcpy(mgr + 0x30, &nb, 8); memcpy(mgr + 0x38, &ne, 8); memcpy(mgr + 0x40, &ne, 8);
    g_roster_swapped = 1;
    mlog("Ninja Heroes: Roster auf %d Kinder-Eintraege umgestellt", n);
    return 1;
}

static void nh_restore_roster(void) {
    if (!g_roster_swapped) return;
    uint8_t *mgr = *(uint8_t **)(g_base + RVA_SELPARAM_MGR);
    if (mgr) memcpy(mgr + 0x30, g_saved_vec, sizeof g_saved_vec);
    if (mgr && g_saved_rand >= 0) *(int32_t *)(mgr + 0xd8) = g_saved_rand;
    g_saved_rand = -1;
    g_roster_swapped = 0;
    mlog("Ninja Heroes: Roster zurueckgesetzt");
}

/* ---- Ninja-Heroes-Speicherdatei (lokal, getrennt vom Spielstand) ---- */
static void nh_save_choice(int chara_id, int costume) {
    char path[MAX_PATH];
    GetModuleFileNameA(NULL, path, MAX_PATH);
    char *slash = strrchr(path, '\\');
    if (!slash) return;
    strcpy(slash + 1, "ninjaheroes_save.txt");
    FILE *f = fopen(path, "r");
    if (!f) { /* erster Start: alle Kinder auf Level 1 */
        f = fopen(path, "w");
        if (!f) return;
        fprintf(f, "# Ninja Heroes Speicherdatei (getrennt vom Connections-Spielstand)\n");
        fprintf(f, "rang=Akademie-Schueler\nmissionsrang=D\n");
        for (int i = 0; i < 64 && g_kid_ptrs[i]; i++) {
            const char *code = *(const char **)g_kid_ptrs[i];
            if (!code || *(int *)(g_kid_ptrs[i] + 0x10) != 0) continue;
            int dup = 0; /* Figuren mit mehreren Plaetzen (z. B. 1ssk) nur einmal */
            for (int j = 0; j < i && !dup; j++) {
                const char *c2 = *(const char **)g_kid_ptrs[j];
                dup = c2 && *(int *)(g_kid_ptrs[j] + 0x10) == 0 && !strncmp(c2, code, 4);
            }
            if (!dup) fprintf(f, "level.%.4s=1\nep.%.4s=0\n", code, code);
        }
        fclose(f);
        mlog("Ninja Heroes: Speicherdatei neu angelegt (alle Kinder Level 1)");
    } else {
        fclose(f);
    }
    f = fopen(path, "a");
    if (f) { fprintf(f, "gewaehlt=%d\nkostuem=%d\n", chara_id, costume); fclose(f); }
    mlog("Ninja Heroes: gewaehlte Figur-ID %d (Kostuem %d) gespeichert", chara_id, costume);
}

/* zuletzt gespeicherte Figur (letzte Zeile "gewaehlt=N"), 0 = keine; v46: Kostuem = "kostuem=" nach dieser Zeile
   (aeltere Speicherdateien ohne Kostuem -> 0) */
static int nh_load_choice(void) {
    char path[MAX_PATH], line[128];
    GetModuleFileNameA(NULL, path, MAX_PATH);
    char *slash = strrchr(path, '\\');
    if (!slash) return 0;
    strcpy(slash + 1, "ninjaheroes_save.txt");
    FILE *f = fopen(path, "r");
    int id = 0;
    g_nh_saved_costume = 0;
    if (!f) return 0;
    while (fgets(line, sizeof line, f)) {
        int v;
        if (sscanf(line, "gewaehlt=%d", &v) == 1 && v > 0) { id = v; g_nh_saved_costume = 0; }
        if (sscanf(line, "kostuem=%d", &v) == 1 && v >= 0 && v < 64) g_nh_saved_costume = v;
    }
    fclose(f);
    return id;
}

/* ==== v44: eigene Texte nur in Ninja-Heroes-Fenstern ====
   Alle Menue-/Fenstertexte laufen ueber die Nachrichten-Suche des Spiels:
   0x10b7460(mgr, schluessel) - Text-Schluessel (ExternalInterface MessageConvert -> 0x109b0c0, Fenster-Knoepfe
   "MSG_Yes"/"MSG_No" in ccUiFlashDialog 0x813160, ...), 0x10b73a0(mgr, crc) - CRC (0x109b080 u. a.).
   Rueckgabe Eintrag: +0x10 Feld a (Name), +0x18 Feld b (Text); NULL = nicht gefunden.
   Beide Haken (HOOK_RET) liefern fuer unsere Schluessel einen eigenen Eintrag, aber NUR solange g_msg_scope das passende
   Ninja-Heroes-Fenster meldet (Startmenue / Startabfrage) -> alle Connections-Menues bleiben unveraendert. Passt die
   EXE nicht (Haken nicht gesetzt), erscheinen einfach die nativen Texte. Schluessel = native Storm-4-Schluessel. */
enum { NH_MSG_START = 1, NH_MSG_ASK = 2, NH_MSG_ASK2 = 4, NH_MSG_SHOP = 8, NH_MSG_BATTLE = 16, NH_MSG_NINJA = 32,
       NH_MSG_TRAVEL = 64 };
static char g_nj_ask_txt[192] = "?"; /* v71: "Moechtest du <Name> mit 40 Karten erwecken?" */
static volatile int g_msg_scope;
/* Laufzeit-Eintrag wie die Connections-Nachrichtendatei (0x30 Byte): +0 CRC, +8 Sprecher-Schluessel, +0x10 Name,
   +0x18 Text, +0x20/+0x24/+0x28 Zahlen (ohne Stimme 0 / -1 / 65535) */
typedef struct { uint64_t r0; const char *spk; const char *a, *b; uint64_t r4, r5, r6, r7; } NhMsgEntry;
/* v51: Sprecher fuer das Laden-Sprechfenster (eigener Schluessel, Text = Name wie speaker_0013 -> "Naruto") */
#define NH_SPK_SHOP "nh_speaker_kramladen"
#define NH_NAME_SHOP "Kramladen-Mitarbeiter"
#define NH_SPK_TRAVEL "nh_speaker_wache"   /* v85 */
#define NH_NAME_TRAVEL "Konoha-Wache"
static const struct { const char *key; int scope; const char *text; const char *name, *spk; } NH_MSGS[] = {
    /* Startmenue (start_top): Punkte eventcheck_000 / collection_000 / advStartMenu_015 + passende Hilfezeile */
    {"eventcheck_000", NH_MSG_START, "Ninjas", NULL, NULL},
    {"collection_000", NH_MSG_START, "Team-Formation", NULL, NULL},
    {"advStartMenu_015", NH_MSG_START, "Ausr\303\274stung", NULL, NULL}, /* v84: Nutzer "Erhoehen -> Ausruestung" */
    /* v75: versteckter Storm-4-Punkt "Erinnerungen" (advStartMenu_014, Hilfe advStartMenu_008) = Online Profil;
       Hilfe = nativer Connections-Text des Karten-Menues */
    {"advStartMenu_014", NH_MSG_START, "Online Profil", NULL, NULL},
    {"advStartMenu_008", NH_MSG_START, "Bearbeite deine Ninja-Info-Karte.", NULL, NULL},
    {"eventcheck_001", NH_MSG_START, "Sieh dir deine Ninjas an.", NULL, NULL},
    {"collection_002", NH_MSG_START, "Stelle dein Team zusammen.", NULL, NULL},
    {"tutorial_check_012", NH_MSG_START, "R\303\274ste deine Ninjas mit Ausr\303\274stung aus.", NULL, NULL},
    /* Startabfrage: Frage + Knoepfe (Ja = Neues Spiel, Nein = Fortfahren) */
    {"advMainMenu_007", NH_MSG_ASK, "Wie m\303\266chtest du Ninja Heroes spielen?", NULL, NULL},
    {"MSG_Yes", NH_MSG_ASK, "Neues Spiel", NULL, NULL},
    {"MSG_No", NH_MSG_ASK, "Fortfahren", NULL, NULL},
    /* Rueckfrage nach "Neues Spiel" (Knoepfe nativ Ja/Nein) */
    {"advMainMenu_007", NH_MSG_ASK2,
     "M\303\266chtest du Ninja Heroes wirklich von vorn beginnen?\nDein bisheriger Fortschritt geht verloren.", NULL, NULL},
    /* v51: Bandai-Warenhaus - Storm-4-Texte (Connections kennt town_shop_* nicht), Name im Sprechfenster;
       MSG_PrevPage (Tastenhilfe der Kaufliste) fehlt in Connections */
    {"town_shop_0002", NH_MSG_SHOP, "Willkommen!", NH_NAME_SHOP, NH_SPK_SHOP},
    {"town_shop_0003", NH_MSG_SHOP, "Danke, und komm bald wieder!", NH_NAME_SHOP, NH_SPK_SHOP},
    {NH_SPK_SHOP, NH_MSG_SHOP, NH_NAME_SHOP, NULL, NULL},
    {"MSG_PrevPage", NH_MSG_SHOP, "Vorige", NULL, NULL},
    /* v54: Ninja Battle - Frage vor dem Kampf (nativer deutscher Storm-4-Abenteuer-Text), Knoepfe nativ Ja/Nein */
    {"nh_nb_ask", NH_MSG_BATTLE, "Herausforderung annehmen?", NULL, NULL},
    /* v71: Menue "Ninjas" - Frage vor dem Erwachen (Knoepfe nativ Ja/Nein) */
    {"nh_nj_ask", NH_MSG_NINJA, g_nj_ask_txt, NULL, NULL},
    /* v85: Reise-NPC (Konoha-Wache) - Frage (Knoepfe nativ Ja/Nein), bei Ja Sprechfenster mit Namen */
    {"nh_tv_ask", NH_MSG_TRAVEL, "M\303\266chtest du reisen?", NULL, NULL},
    {"nh_tv_soon", NH_MSG_TRAVEL, "Reisen ist bald m\303\266glich. Komm sp\303\244ter wieder!", NH_NAME_TRAVEL, NH_SPK_TRAVEL},
    {NH_SPK_TRAVEL, NH_MSG_TRAVEL, NH_NAME_TRAVEL, NULL, NULL},
};
#define NH_MSG_N ((int)(sizeof NH_MSGS / sizeof NH_MSGS[0]))
static volatile int g_msg_hits[NH_MSG_N];
static uint32_t g_msg_crc[NH_MSG_N];
static NhMsgEntry g_msg_e[NH_MSG_N];
/* Schluessel-CRC wie 0x127c020 (CRC32 MSB-first, Start/Ende invertiert) */
static uint32_t nh_key_crc(const char *s) {
    uint32_t c = 0xFFFFFFFFu;
    for (; *s; s++) {
        c ^= (uint32_t)(uint8_t)*s << 24;
        for (int k = 0; k < 8; k++) c = (c & 0x80000000u) ? (c << 1) ^ 0x04C11DB7u : (c << 1);
    }
    return ~c;
}
static void nh_msg_init(void) {
    for (int i = 0; i < NH_MSG_N; i++) {
        g_msg_crc[i] = nh_key_crc(NH_MSGS[i].key);
        memset(&g_msg_e[i], 0, sizeof g_msg_e[i]);
        g_msg_e[i].r0 = g_msg_crc[i];
        g_msg_e[i].a = ""; /* wie die nativen Menue-Eintraege: Feld a leer, Text in Feld b */
        g_msg_e[i].b = NH_MSGS[i].text;
        if (NH_MSGS[i].name) { /* v51: Sprechfenster-Zeile wie Connections ohne Stimme (0, -1, 65535, 0) */
            g_msg_e[i].spk = NH_MSGS[i].spk;
            g_msg_e[i].a = NH_MSGS[i].name;
            g_msg_e[i].r4 = 0xFFFFFFFF00000000ull;
            g_msg_e[i].r5 = 0xFFFFull;
        }
    }
}
static void nh_msg_scope(int sc) {
    for (int i = 0; i < NH_MSG_N; i++) g_msg_hits[i] = 0;
    g_msg_scope = sc;
}
static NhMsgEntry *nh_msg_find(const char *key, uint32_t crc) {
    int sc = g_msg_scope;
    if (!sc) return NULL;
    for (int i = 0; i < NH_MSG_N; i++) {
        if (!(NH_MSGS[i].scope & sc)) continue;
        if (key ? strcmp(key, NH_MSGS[i].key) != 0 : crc != g_msg_crc[i]) continue;
        if (!g_msg_hits[i]++) mlog("Text: %s -> eigener Text (%s)", NH_MSGS[i].key, key ? "Schluessel" : "CRC");
        return &g_msg_e[i];
    }
    return NULL;
}
/* Haken 0x10b7460 / 0x10b73a0: Rueckgabe != NULL -> statt der Suche im Spiel */
void *nh_msg_by_key(void *mgr, const char *key, void *a3, void *ret) {
    (void)mgr; (void)a3; (void)ret;
    if (!key || !g_msg_scope) return NULL;
    return nh_msg_find(key, 0);
}
void *nh_msg_by_crc(void *mgr, uintptr_t crc, void *a3, void *ret) {
    (void)mgr; (void)a3; (void)ret;
    if (!g_msg_scope) return NULL;
    return nh_msg_find(NULL, (uint32_t)crc);
}
#define RVA_MSG_BY_KEY 0x10b7460
#define RVA_MSG_BY_CRC 0x10b73a0
static const uint8_t ORIG_MSG_BY_KEY[6] = {0x40, 0x53, 0x48, 0x83, 0xec, 0x20};       /* push rbx; sub rsp, 0x20 */
static const uint8_t ORIG_MSG_BY_CRC[7] = {0x48, 0x8b, 0x49, 0x18, 0x44, 0x8b, 0xd2}; /* mov rcx,[rcx+0x18]; mov r10d,edx */

/* ---- Fortfahren / Neu anfangen: natives Ja/Nein-Fenster (ccUiFlashDialog) ----
   Aufbau wie Optionen "Ohne Speichern beenden" (ccStateOptionSelect::ExitConfirmationEnter 0x8e6af0):
   0x1272600(0x220, datei, zeile) -> Ctor 0x810320(dlg, name, 0) -> Text 0x813160(dlg, nachrichten-schluessel, 1)
   -> 0x812cd0(dlg, 0) -> [dlg+0x1fc] = 1 -> 0x8114d0 -> 0x810d90(0), 0x810d90(1) -> 0x8118a0 -> Oeffnen 0x8116a0.
   Fertig: [dlg+0x1d4] == 3, Ergebnis 0x811550 = [dlg+0x1d0]: 0 Ja, 1 Nein, -1 Zurueck (dort wie Nein).
   Schliessen 0x8e6c50: 0x811870(dlg), dann Vtable[0](dlg, 1).
   Text advMainMenu_007 (nativ, dt.: "Moechtest du diese Episode wirklich von vorn beginnen?"): Ja = neue Figur
   waehlen, Nein/Zurueck = mit der gespeicherten Figur weiter.
   v44 (Nutzerwunsch): solange das Fenster offen ist, liefert die Text-Schicht (NH_MSG_ASK) "Wie moechtest du Ninja
   Heroes spielen?" mit den Knoepfen "Neues Spiel" (Ja, 0) / "Fortfahren" (Nein, 1). Neues Spiel -> zweites Fenster
   (NH_MSG_ASK2, Ja/Nein) "Moechtest du Ninja Heroes wirklich von vorn beginnen? Dein bisheriger Fortschritt geht
   verloren." Ja -> Figurenauswahl, Fortschritt wird erst bei bestaetigter Figur zurueckgesetzt (Abbruch = nichts
   verloren); Nein/Zurueck -> wieder die erste Frage.
   Ort: Hauptmenue-Zustand Decide (0x891660, jedes Bild): wartet nativ, bis das Menue zu ist (0x782ab0([+0x90])) und
   die Hintergrund-Animation (Narutos Abgang) fertig ist (0x79bd80([0x21d7608])), dann -> 0x1c FadeOut. Der Haken
   haelt Decide genau an dieser Stelle an, solange das Fenster offen ist. */
#define RVA_MENU_DECIDE   0x891660
#define RVA_GAME_ALLOC     0x1272600 /* (groesse, datei, zeile) */
#define RVA_BG_MGR_PTR         0x21d7608
static const uint8_t ORIG_MENU_DECIDE[6] = {0x40, 0x53, 0x48, 0x83, 0xec, 0x20}; /* push rbx; sub rsp, 0x20 */
#define RVA_MENU_UI_CLOSED 0x782ab0
#define RVA_BG_ANIM_DONE   0x79bd80
#define RVA_DLG_CTOR       0x810320
#define RVA_DLG_SET_MSG    0x813160
#define RVA_DLG_812CD0     0x812cd0
#define RVA_DLG_8114D0     0x8114d0
#define RVA_DLG_810D90     0x810d90
#define RVA_DLG_8118A0     0x8118a0
#define RVA_DLG_OPEN       0x8116a0
#define RVA_DLG_CLOSE      0x811870
#define NH_ASK_MSG "advMainMenu_007"
static uint8_t *g_nh_dlg;
static int g_nh_dlg_step;               /* v44: 1 = "Wie moechtest du spielen?", 2 = Rueckfrage "wirklich neu?" */
static uint8_t *nh_dialog_open(const char *msg) {
    typedef void (*F1)(void *);
    typedef void (*F2)(void *, int);
    uint8_t *d = ((uint8_t *(*)(size_t, const char *, int))(g_base + RVA_GAME_ALLOC))(0x220, "ninjaheroes.c", __LINE__);
    if (!d) return NULL;
    ((void (*)(void *, const char *, int))(g_base + RVA_DLG_CTOR))(d, "NinjaHeroesContinue", 0);
    ((void (*)(void *, const char *, int))(g_base + RVA_DLG_SET_MSG))(d, msg, 1);
    ((F2)(g_base + RVA_DLG_812CD0))(d, 0);
    *(int32_t *)(d + 0x1fc) = 1;
    ((F1)(g_base + RVA_DLG_8114D0))(d);
    ((F2)(g_base + RVA_DLG_810D90))(d, 0);
    ((F2)(g_base + RVA_DLG_810D90))(d, 1);
    ((F1)(g_base + RVA_DLG_8118A0))(d);
    ((F1)(g_base + RVA_DLG_OPEN))(d);
    return d;
}
static void nh_dialog_free(uint8_t *d) {
    ((void (*)(void *))(g_base + RVA_DLG_CLOSE))(d);
    void (**vt)(void *, int) = *(void (***)(void *, int))d;
    vt[0](d, 1);
}
/* Rueckgabe 1 = Decide in diesem Bild nicht ausfuehren */
int nh_menu_decide(uint8_t *scene, void *a2, void *a3, void *ret) {
    (void)a2; (void)a3; (void)ret;
    if (g_nh_stage != NH_ARMED || g_nh_ask_done || !scene) return 0;
    if (!g_nh_dlg) {
        void *ui = *(void **)(scene + 0x90), *bg = *(void **)(g_base + RVA_BG_MGR_PTR);
        static int wait_frames;
        if (!ui || !bg || !((int (*)(void *))(g_base + RVA_MENU_UI_CLOSED))(ui)) { wait_frames = 0; return 0; }
        if (!((int (*)(void *))(g_base + RVA_BG_ANIM_DONE))(bg)) {
            /* Sicherung (v27-Haenger): Animation nach 4 s immer noch nicht fertig -> Fertig-Bit selbst setzen
               ([bg+0xa0]+0x38 Bit 0, wie 0x560c08), sonst bleibt das Hauptmenue fuer immer stehen */
            if (++wait_frames < 240) return 0;
            uint8_t *anim = *(uint8_t **)((uint8_t *)bg + 0xa0);
            if (anim) anim[0x38] |= 1;
            mlog("Ninja Heroes: Bestaetigungs-Animation endet nicht (Schleife?) - als fertig markiert");
            wait_frames = 0;
            return 0;
        }
        wait_frames = 0;
        g_nh_saved_choice = nh_load_choice();
        if (g_nh_saved_choice <= 0) {
            g_nh_ask_done = 1;
            mlog("Ninja Heroes: keine gespeicherte Figur - direkt zur Figurenauswahl");
            return 0;
        }
        g_nh_reset_pending = 0;
        nh_msg_scope(NH_MSG_ASK); /* vor dem Anlegen: die Knopftexte holt 0x813160 sofort */
        g_nh_dlg = nh_dialog_open(NH_ASK_MSG);
        g_nh_dlg_step = 1;
        if (!g_nh_dlg) {
            nh_msg_scope(0);
            g_nh_ask_done = 1;
            mlog("Ninja Heroes: Abfrage-Fenster nicht angelegt - Figurenauswahl");
            return 0;
        }
        mlog("Ninja Heroes: Abfrage \"Wie moechtest du spielen?\" geoeffnet (gespeicherte Figur %d, Fenster %p)",
             g_nh_saved_choice, g_nh_dlg);
        return 1;
    }
    if (*(int32_t *)(g_nh_dlg + 0x1d4) != 3) return 1; /* Fenster offen */
    int r = *(int32_t *)(g_nh_dlg + 0x1d0), step = g_nh_dlg_step;
    nh_dialog_free(g_nh_dlg);
    g_nh_dlg = NULL;
    nh_msg_scope(0);
    if (step == 1 && r == 0) {
        /* Neues Spiel -> Rueckfrage (Ja/Nein) */
        mlog("Ninja Heroes: Abfrage beantwortet (0 = Neues Spiel) -> Rueckfrage");
        nh_msg_scope(NH_MSG_ASK2);
        g_nh_dlg = nh_dialog_open(NH_ASK_MSG);
        g_nh_dlg_step = 2;
        if (g_nh_dlg) return 1;
        nh_msg_scope(0);
        mlog("Ninja Heroes: Rueckfrage-Fenster nicht angelegt - Neues Spiel ohne Rueckfrage");
        r = 0; step = 2;
    }
    if (step == 2 && r != 0) {
        /* Rueckfrage Nein/Zurueck -> wieder zur ersten Frage */
        mlog("Ninja Heroes: Rueckfrage beantwortet (%d = %s) -> zurueck zur Abfrage", r, r == 1 ? "Nein" : "Zurueck");
        nh_msg_scope(NH_MSG_ASK);
        g_nh_dlg = nh_dialog_open(NH_ASK_MSG);
        g_nh_dlg_step = 1;
        if (g_nh_dlg) return 1;
        nh_msg_scope(0);
        r = 1; step = 1; /* Fenster nicht anlegbar: sicherer Weg = Fortfahren */
    }
    g_nh_ask_done = 1;
    if (step == 2) { /* Rueckfrage Ja */
        g_nh_continue = 0;
        g_nh_reset_pending = 1;
        mlog("Ninja Heroes: Rueckfrage beantwortet (0 = Ja) -> Neues Spiel (Figurenauswahl; Fortschritt wird bei "
             "bestaetigter Figur zurueckgesetzt)");
    } else {
        g_nh_continue = 1;
        mlog("Ninja Heroes: Abfrage beantwortet (%d = %s) -> Fortfahren mit gespeicherter Figur", r,
             r == 1 ? "Fortfahren" : "Zurueck");
    }
    return 0; /* Decide laeuft nativ weiter -> FadeOut */
}

/* ---- Eigenschaft "advBtlSelParam" fuer die Dauer der Ninja-Heroes-Auswahl bereitstellen ----
   Wie ccSceneEpisodeBoardRoot (0xb1d3ec): Parameter-Objekt (Klasse wie BattleSelectParam, 0x1880 Byte,
   Ctor 0x939260), typisierter Verweis (Vtable 0x1773e30, +8 = 1 -> besitzt Objekt, +0x10 Objekt),
   Halter (Vtable 0x17731a0, +8 Verweis), Einfuegen 0x217500(store, &aus, &{hash, halter}).
   Entfernen 0x10b0030(store, &besitzer, name) gibt Halter, Verweis und Objekt mit Spiel-Allokator frei. */
#define RVA_GAME_ALLOC     0x1272600 /* (groesse, datei, zeile) */
#define RVA_PARAM_CTOR     0x939260
#define RVA_PROP_INSERT    0x217500
#define RVA_PROP_REMOVE    0x10b0030
#define RVA_NAME_HASH      0x127c020
#define RVA_VT_PROP_HOLDER 0x17731a0
#define RVA_VT_PROP_REF    0x1773e30
#define PARAM_SIZE         0x1880
typedef void *(*AllocFn)(size_t, const char *, int);
typedef void (*CtorFn)(void *);
typedef uint32_t (*HashFn)(const char *);
typedef void (*PropInsertFn)(void *, void *, void *);
typedef void (*PropRemoveFn)(void *, int *, const char *);
static int g_nh_owner = 0x4e48; /* Besitzer-Kennung (nur != 0 noetig) */
/* Beide Eigenschaften gibt es in der Besonderen Geschichte (gleiche Klasse). Die Auswahl-UI 0x74a220 liest
   "BattleSelectParam" OHNE Null-Pruefung; die Wahl steht danach in beiden bei +0xF0. */
static const char *const NH_PROPS[2] = {"BattleSelectParam", "advBtlSelParam"};
static uint8_t *g_nh_param[2];  /* gehoeren dem Spiel (werden beim Entfernen freigegeben) */

static int nh_prop_create_one(int k) {
    const char *name = NH_PROPS[k];
    void *store = *(void **)(g_base + RVA_PROP_STORE);
    if (!store) { mlog("Ninja Heroes: kein Property-Store"); return 0; }
    uint8_t *node = ((PropLookupFn)(g_base + RVA_PROP_LOOKUP))(store, name);
    uint8_t *holder0 = NULL;
    if (node && safe_read(node + 8, &holder0, 8) && holder0) {
        mlog("Ninja Heroes: %s existiert bereits - nicht angelegt", name);
        return 0;
    }
    AllocFn alloc = (AllocFn)(g_base + RVA_GAME_ALLOC);
    uint8_t *obj = alloc(PARAM_SIZE, "ninjaheroes.c", __LINE__);
    uint8_t *ref = alloc(0x18, "ninjaheroes.c", __LINE__);
    uint8_t *holder = alloc(0x10, "ninjaheroes.c", __LINE__);
    if (!obj || !ref || !holder) { mlog("Ninja Heroes: Speicher fuer %s fehlt", name); return 0; }
    memset(obj, 0, PARAM_SIZE);
    ((CtorFn)(g_base + RVA_PARAM_CTOR))(obj);
    /* Werte wie in der funktionierenden Story-Auswahl (Abzuege 01/02): +0x594 = 1, +0x598 = 2, +0x59C = 1 */
    *(int *)(obj + 0x594) = 1; *(int *)(obj + 0x598) = 2; *(int *)(obj + 0x59c) = 1;
    void *vt_ref = g_base + RVA_VT_PROP_REF, *vt_holder = g_base + RVA_VT_PROP_HOLDER;
    memset(ref, 0, 0x18);
    memcpy(ref, &vt_ref, 8); *(int *)(ref + 8) = 1; memcpy(ref + 0x10, &obj, 8);
    memcpy(holder, &vt_holder, 8); memcpy(holder + 8, &ref, 8);
    struct { uint32_t hash; uint32_t pad; void *holder; } pair = {((HashFn)(g_base + RVA_NAME_HASH))(name), 0, holder};
    uint8_t out[0x20];
    ((PropInsertFn)(g_base + RVA_PROP_INSERT))(store, out, &pair);
    g_nh_param[k] = obj;
    mlog("Ninja Heroes: %s angelegt (Objekt %p)", name, obj);
    return 1;
}

static int nh_prop_remove_one(int k) {
    if (!g_nh_param[k]) return 0;
    int id = 0, costume = 0;
    safe_read(g_nh_param[k] + 0xf0, &id, 4); /* gewaehlte Figur, vor dem Freigeben lesen */
    safe_read(g_nh_param[k] + 0xf4, &costume, 4); /* v46: Kostuem (playerSettingParam-Kostuem, Abzug 1nrt02 = 2) */
    if (k == 0) g_nh_sel_costume = costume >= 0 && costume < 64 ? costume : 0;
    void *store = *(void **)(g_base + RVA_PROP_STORE);
    if (store) ((PropRemoveFn)(g_base + RVA_PROP_REMOVE))(store, &g_nh_owner, NH_PROPS[k]);
    g_nh_param[k] = NULL;
    mlog("Ninja Heroes: %s entfernt (+0xF0 = %d, +0xF4 = %d)", NH_PROPS[k], id, costume);
    return id;
}

static int nh_prop_remove(void) {
    int a = nh_prop_remove_one(0), b = nh_prop_remove_one(1);
    return a ? a : b;
}

static int nh_prop_create(void) {
    if (!nh_prop_create_one(0)) return 0;
    if (!nh_prop_create_one(1)) { nh_prop_remove(); return 0; }
    return 1;
}

/* ---- Diagnose (Mess-Version): wie weit kommt ccSceneAdvCharacterSelect? ---- */
static const struct { uint32_t rva; const char *name; } DIAG_SITES[] = {
    {0x679330, "AdvCharSel: Szene betreten (0x679330)"},
    {0x679480, "AdvCharSel: vfunc4 (0x679480)"},
    {0x677f90, "AdvCharSel: Zustand Load (Steuerung)"},
    {0x6783d0, "AdvCharSel: Zustand Select (Betreten)"},
    {0x678420, "AdvCharSel: Zustand Select (Steuerung)"},
    {0x678950, "AdvCharSel: Zustand FadeOut (Steuerung)"},
};
#define DIAG_N (sizeof DIAG_SITES / sizeof DIAG_SITES[0])
static volatile LONG g_diag_count[DIAG_N];
static void *volatile g_cs_scene;
static void diag_hit(int k, void *rcx) {
    if (InterlockedIncrement(&g_diag_count[k]) == 1) mlog("Diagnose: %s erstmals (rcx=%p)", DIAG_SITES[k].name, rcx);
    if (k == 0) g_cs_scene = rcx;
}

/* ---- Story-Aufbau der Auswahl (wie ccSceneCommonBattleSetup 0x15d, Update 0xb04210) ----
   Ladebildschirm: m_uiFlashLoading = [0x21d74d8] (ccGame+0x6c58). Start 0x794700(ui, Typ): Typ 1 = Vollbild mit
   Tipps + Ladebalken (load_cmn/tips.swf, laedt selbst, Blende sofort zu), Typ 4 = kleines Symbol.
   Aktiv 0x794640(ui), Ende 0x794150(ui) (0x3-Load-Verlassen ruft das nativ auf).
   Hintergrund: Eigenschaft "BattleModeSelectBg" (ccUiBattleModeSelectBg, 3D bg_freebtl1) -> 0x71a2a0(bg) +
   0x71a310(bg, 1) = sichtbar (0x3-fadeIn im direkten Weg schaltet ihn mit 0 aus). Danach blendet 0x149 selbst ein. */
#define RVA_LOADING_UI_PTR 0x21d74d8
#define RVA_LOADING_START  0x794700
#define RVA_LOADING_ACTIVE 0x794640
#define RVA_LOADING_END    0x794150
#define RVA_BG_PREPARE     0x71a2a0
#define RVA_BG_SET_VISIBLE 0x71a310
#define LOADING_FULLSCREEN 1
#define LOADING_ICON       4 /* kleines Lade-Symbol (xcmn_icon "StartLoad") */
static void nh_loading_start(int type) {
    void *ui = *(void **)(g_base + RVA_LOADING_UI_PTR);
    if (!ui) { mlog("Ninja Heroes: kein Lade-UI"); return; }
    ((void (*)(void *, int))(g_base + RVA_LOADING_START))(ui, type);
    mlog("Ninja Heroes: Ladebildschirm gestartet (Typ %d)", type);
}
static void nh_loading_end_if_active(void) {
    void *ui = *(void **)(g_base + RVA_LOADING_UI_PTR);
    if (ui && ((int (*)(void *))(g_base + RVA_LOADING_ACTIVE))(ui)) {
        ((void (*)(void *))(g_base + RVA_LOADING_END))(ui);
        mlog("Ninja Heroes: Ladebildschirm beendet (Sicherung)");
    }
}
static void nh_set_ui_visible(const char *prop, int visible);
static void nh_show_charsel_bg(void) {
    void *store = *(void **)(g_base + RVA_PROP_STORE);
    uint8_t *node = store ? ((PropLookupFn)(g_base + RVA_PROP_LOOKUP))(store, "BattleModeSelectBg") : NULL;
    uint8_t *ref = NULL, *bg = NULL;
    if (!node || !safe_read(node + 8, &ref, 8) || !ref || !safe_read(ref + 0x10, &bg, 8) || !bg) {
        mlog("Ninja Heroes: Auswahl-Hintergrund nicht gefunden");
        return;
    }
    ((void (*)(void *))(g_base + RVA_BG_PREPARE))(bg);
    ((void (*)(void *, int))(g_base + RVA_BG_SET_VISIBLE))(bg, 1);
    mlog("Ninja Heroes: Auswahl-Hintergrund eingeblendet (%p)", bg);
}
/* Auswahl-Umgebung (BG + 3D-Modell) aus-/einblenden, z. B. vor der Hub-Szene */
static void nh_set_ui_visible(const char *prop, int visible) {
    void *store = *(void **)(g_base + RVA_PROP_STORE);
    uint8_t *node = store ? ((PropLookupFn)(g_base + RVA_PROP_LOOKUP))(store, prop) : NULL;
    uint8_t *ref = NULL, *obj = NULL;
    if (!node || !safe_read(node + 8, &ref, 8) || !ref || !safe_read(ref + 0x10, &obj, 8) || !obj) return;
    if (!strcmp(prop, "BattleModeSelectBg")) {
        ((void (*)(void *, int))(g_base + RVA_BG_SET_VISIBLE))(obj, visible);
    } else { /* ccUiCharacterSelect3DModel: 0x7213e0 + 0x722110 (wie 0x3-fadeIn / 0x149-Load) */
        ((void (*)(void *, int))(g_base + 0x7213e0))(obj, visible);
        ((void (*)(void *, int))(g_base + 0x722110))(obj, visible);
    }
    mlog("Ninja Heroes: %s %s", prop, visible ? "eingeblendet" : "ausgeblendet");
}

/* ---- Hub (Durchstich): native Stand-Demo ccSceneDemo 0x14a ----
   Start wie 0x572340: Eigenschaft "advDemoId" (nucc-String: Basis 0x1273620, Vtable 0x1761658, std::string ab +0x18,
   Laenge +0x28, Kapazitaet +0x30; Zuweisen 0xb2580) -> PUSH 0x14a. 0x14a laedt Gebiet laut advStaStageParam
   (0x153), Ladebildschirm, spielt das Lua-Skript aus sta_script.xfbin. Ihr End-Zustand (2) fordert NICHTS an
   (in der Story uebernimmt der Story-Ablauf) -> die DLL geht dann nativ ins Hauptmenue zurueck (POP BIS 0x7).
   Registrieren einer String-Eigenschaft ohne Besitz: 0x4ea3a0(store, &besitzer, name, objekt). */
#define SCENE_DEMO              0x14a
#define RVA_NUCC_OBJ_INIT       0x1273620
#define RVA_VT_NUCC_STRING      0x1761658
#define RVA_STRING_ASSIGN       0xb2580
#define RVA_PROP_INSERT_STRING  0x4ea3a0
#define RVA_DEMO_UPDATE         0x880790 /* ccSceneDemo Update (Vtable-Platz 4), Zustandsmaschine inline bei +0x128 */
#define RVA_ADV_MGR_GET         0x58b030 /* Abenteuer-Verwalter ([0x21934d0]+0x338) */
#define RVA_ADV_SUBMGR_CREATE1  0x578df0 /* wie Story (0x86de97): Unterverwalter anlegen, falls fehlend */
#define RVA_ADV_SUBMGR_CREATE2  0x579100 /* wie Story (0x86de9f): u. a. +0x21070 Stand-Demo-Gebiete */
/* Eigene Hub-Szenen (build_hub.py): nh_hub_<code> auf STAGE_SI00A; nur 1nrt/1skr/1ssk haben native Steh-Animationen */
static const char *g_hub_demo = "nh_hub_1nrt";
static char g_shop_demo_buf[32] = "nh_shop_1nrt"; /* v49: Bandai-Warenhaus je Kind/Kostuem (build_hub.py shop_scene_name) */
#define NH_HUB_DEMO (g_area == AREA_SHOP ? (const char *)g_shop_demo_buf : g_hub_demo)
/* Figur-ID (characode, 1-basiert) -> Kuerzel; je Kind gibt es die Szene nh_hub_<code> (build_hub.py) */
static const struct { int id; const char *code; } NH_KID_CODES[] __attribute__((unused)) = { /* v74: Hub-Figuren jetzt nh_hub_chars */
    {46, "1nrt"}, {47, "1ssk"}, {48, "1skr"}, {49, "1roc"}, {50, "1nej"}, {51, "1hnt"}, {52, "1gar"}, {97, "1ten"},
    {98, "1ino"}, {99, "1sik"}, {100, "1tyo"}, {101, "1kib"}, {103, "1sin"}, {104, "1tmr"}, {105, "1knk"}};
static char g_hub_demo_buf[32] = "nh_hub_1nrt";
static char g_hub_code[8] = "1nrt";
static int g_hub_chara = 46, g_hub_costume; /* v46: Figur-ID + Kostuem der Hub-Figur (Porträt, Kostuem-Szene) */
/* v46: Kostueme - je Kostuem > 0 baut build_hub.py eine Szene nh_hub_<code>_<kostuem> (ccCreateCast mit Kostuem wie
   die native Vorlage ads_s010_sta_020); Liste in nh_motion_gen.h. Unbekanntes Kostuem -> Grundszene. */
#include "nh_motion_gen.h"
static void nh_pick_hub_demo(int chara, int costume) {
    const char *code = NULL, *model = NULL;
    for (int i = 0; i < NH_HUB_CHAR_N; i++) /* v74: Kinder + Erwachsene mit Hub-Szene (nh_motion_gen.h) */
        if (nh_hub_chars[i].id == chara) code = nh_hub_chars[i].code;
    strcpy(g_hub_code, code ? code : "1nrt");
    g_hub_chara = code ? chara : 46;
    g_hub_costume = 0;
    for (int i = 0; code && costume > 0 && i < NH_COSTUME_N; i++)
        if (nh_costume[i].chara == chara && nh_costume[i].costume == costume) { g_hub_costume = costume; model = nh_costume[i].model; }
    if (g_hub_costume) sprintf(g_hub_demo_buf, "nh_hub_%s_%d", g_hub_code, g_hub_costume);
    else sprintf(g_hub_demo_buf, "nh_hub_%s", g_hub_code);
    if (g_hub_costume) sprintf(g_shop_demo_buf, "nh_shop_%s_%d", g_hub_code, g_hub_costume);
    else sprintf(g_shop_demo_buf, "nh_shop_%s", g_hub_code);
    g_hub_demo = g_hub_demo_buf;
    nh_area_reset(); /* v49: Hub beginnt immer in Konoha */
    mlog("Ninja Heroes: Hub-Szene fuer Figur %d Kostuem %d: %s%s%s%s", chara, costume, g_hub_demo,
         code ? "" : " (unbekannt: Ersatz 1nrt)", model ? " Modell " : (costume > 0 ? " (Kostuem ohne Szene: Grundfigur)" : ""),
         model ? model : "");
}
static const uint8_t ORIG_DEMO_UPDATE[5] = {0x48, 0x89, 0x5c, 0x24, 0x08};
static uint8_t g_demo_id_obj[0x40] __attribute__((aligned(16)));
static int g_demo_id_ready, g_demo_prop;
static volatile int g_demo_end_sent;
static void nh_demo_prop_remove(void) {
    if (!g_demo_prop) return;
    void *store = *(void **)(g_base + RVA_PROP_STORE);
    if (store) ((PropRemoveFn)(g_base + RVA_PROP_REMOVE))(store, &g_nh_owner, "advDemoId");
    g_demo_prop = 0;
    mlog("Ninja Heroes: advDemoId entfernt");
}
static int nh_demo_start(void *mgr) {
    void *store = *(void **)(g_base + RVA_PROP_STORE);
    if (!store || !mgr) return 0;
    uint8_t *o = g_demo_id_obj;
    if (!g_demo_id_ready) {
        ((void (*)(void *))(g_base + RVA_NUCC_OBJ_INIT))(o);
        void *vt = g_base + RVA_VT_NUCC_STRING;
        memcpy(o, &vt, 8);
        memset(o + 0x18, 0, 0x10);
        *(uint64_t *)(o + 0x28) = 0;
        *(uint64_t *)(o + 0x30) = 0xf;
        g_demo_id_ready = 1;
    }
    ((void (*)(void *, const char *, size_t))(g_base + RVA_STRING_ASSIGN))(o, NH_HUB_DEMO, strlen(NH_HUB_DEMO));
    ((void (*)(void *, int *, const char *, void *))(g_base + RVA_PROP_INSERT_STRING))(store, &g_nh_owner, "advDemoId", o);
    g_demo_prop = 1;
    g_demo_end_sent = 0;
    nh_set_stage(NH_DEMO);
    mlog("Ninja Heroes: Hub-Szene \"%s\" wird gestartet (PUSH 0x%03x)", NH_HUB_DEMO, SCENE_DEMO);
    ((void (*)(void *, int))(g_base + RVA_SCENE_CHANGE))(mgr, SCENE_DEMO);
    return 1;
}
/* Vorbereitung wie die Story (ccSceneAdvRoot 0x86dda0 / 0x86de20): Unterverwalter anlegen (v9-Absturz: 0x572780
   nutzt [Verwalter+0x21070] ungeprueft) und die Abenteuer-Dateien laden lassen:
   0x5798a0 Film-Einstellungen -> Lader Verwalter+0x18, 0x579920 Stand-Demo-Dateien (st_e_emt, stageFilter,
   staFadeParam, rpg_script, sta_script, staParam, advProgress, advStaStageParam, missionParam) -> Lader +0x58,
   0x579910 advCommonParam -> +0x18. Fertig: 0x127ca80(lader) fuer +0x18 und +0x58 (v10: ohne Laden war die
   Gebiets-Tabelle leer, 0x153 sofort fertig, 0x14a ohne Inhalt -> sofort End). Abbau mit dem Verwalter (0x5794e0). */
#define RVA_ADV_LOAD_MOVIE   0x5798a0
#define RVA_ADV_LOAD_STA     0x579920
#define RVA_ADV_LOAD_COMMON  0x579910
#define RVA_LOADER_READY     0x127ca80
#define RVA_BMS_UPDATE       0x878490
static const uint8_t ORIG_BMS_UPDATE[6] = {0x40, 0x53, 0x48, 0x83, 0xec, 0x20};
static DWORD g_hub_load_tick;
static int nh_hub_prepare(void) {
    uint8_t *adv = ((uint8_t *(*)(void))(g_base + RVA_ADV_MGR_GET))();
    if (!adv) { mlog("Ninja Heroes: kein Abenteuer-Verwalter - Hub nicht gestartet"); return 0; }
    ((void (*)(void *))(g_base + RVA_ADV_SUBMGR_CREATE1))(adv);
    ((void (*)(void *))(g_base + RVA_ADV_SUBMGR_CREATE2))(adv);
    void *sd = NULL;
    safe_read(adv + 0x21070, &sd, 8);
    mlog("Ninja Heroes: Abenteuer-Unterverwalter angelegt (Stand-Demo-Gebiete %p)", sd);
    if (!sd) return 0;
    ((void (*)(void *))(g_base + RVA_ADV_LOAD_MOVIE))(adv);
    ((void (*)(void *))(g_base + RVA_ADV_LOAD_STA))(adv);
    ((void (*)(void *))(g_base + RVA_ADV_LOAD_COMMON))(adv);
    nh_set_ui_visible("BattleModeSelectBg", 0);
    nh_set_ui_visible("ccUiCharacterSelect3DModel", 0);
    nh_loading_start(LOADING_FULLSCREEN);
    g_hub_load_tick = GetTickCount();
    nh_set_stage(NH_DEMO_LOAD);
    mlog("Ninja Heroes: Abenteuer-Dateien werden geladen");
    return 1;
}
/* 0x3 Update (jedes Bild, solange 0x3 oben liegt): warten bis die Abenteuer-Dateien geladen sind */
void nh_bms_update(void *scene, void *a2, void *a3, void *ret) {
    (void)scene; (void)a2; (void)a3; (void)ret;
    if (g_nh_stage == NH_TEAM && g_tf.kind == 1 && (g_op.mode == 1 || g_op.mode == 3)) { /* v75c: Karten-Ansicht */
        op_update(*(void **)(g_base + RVA_SCENE_MGR_PTR));
        return;
    }
    if (g_nh_stage == NH_DEMO && g_tf.pending == 2) { /* v72: Team-Formation - Hub-Szene ist zu, Auswahl anfordern */
        void *m = *(void **)(g_base + RVA_SCENE_MGR_PTR);
        g_tf.pending = 3;
        if (g_tf.kind == 1 ? op_start(m) : tf_start(m)) { nh_set_stage(NH_TEAM); return; }
        mlog("Team-Formation: Auswahl konnte nicht starten - zurueck in den Hub an dieselbe Stelle");
        tf_back_to_hub();
        return;
    }
    if (g_nh_stage == NH_DEMO && g_nb.pending == 2) { /* v54: Ninja Battle - Hub-Szene ist zu, Kampf anfordern */
        void *m = *(void **)(g_base + RVA_SCENE_MGR_PTR);
        g_nb.pending = 3;
        if (nb_battle_start(m)) { nh_set_stage(NH_BATTLE); return; }
        mlog("Ninja Battle: Kampf konnte nicht starten - zurueck in den Hub an dieselbe Stelle");
        nb_props_remove();
        g_nb.pending = 0; g_nb.state = 0; g_nb.resume = 1;
        g_area = AREA_KONOHA; g_area_next = -1; g_area_door = 1;
        nh_loading_start(LOADING_ICON);
        g_area_push = 1; /* naechstes Bild: Hub-Szene wie beim Gebietswechsel */
        return;
    }
    if (g_nh_stage == NH_DEMO && g_area_push) { /* v49: Gebietswechsel - Abenteuer-Dateien sind schon geladen */
        void *m = *(void **)(g_base + RVA_SCENE_MGR_PTR);
        uint8_t *gm = *(uint8_t **)(g_base + 0x21d7490);
        void *p230 = NULL;
        g_area_push = 0;
        if (gm) safe_read(gm + 0x230, &p230, 8);
        void *demo = p230 ? ((void *(*)(void *, const char *))(g_base + 0x56e980))(p230, NH_HUB_DEMO) : NULL;
        mlog("Ninja Heroes: %s -> %s, Szene \"%s\" im Verzeichnis: %p", g_nb.resume ? "Rueckkehr vom Kampf" : "Gebietswechsel",
             g_area == AREA_SHOP ? "Bandai-Warenhaus" : "Konoha", NH_HUB_DEMO, demo);
        if (demo && nh_demo_start(m)) return;
        mlog("Ninja Heroes: Gebietswechsel fehlgeschlagen - zurueck ins Hauptmenue");
        nh_loading_end_if_active();
        nh_set_stage(NH_OFF);
        if (m && ((int (*)(void *, int))(g_base + RVA_SCENE_IN_STACK))(m, SCENE_GAME_MODE_SELECT))
            ((void (*)(void *, int))(g_base + RVA_SCENE_BACK))(m, SCENE_GAME_MODE_SELECT);
        return;
    }
    if (g_nh_stage != NH_DEMO_LOAD) return;
    uint8_t *adv = ((uint8_t *(*)(void))(g_base + RVA_ADV_MGR_GET))();
    void *mgr = *(void **)(g_base + RVA_SCENE_MGR_PTR);
    int (*ready)(void *) = (int (*)(void *))(g_base + RVA_LOADER_READY);
    if (adv && ready(adv + 0x18) && ready(adv + 0x58)) {
        mlog("Ninja Heroes: Abenteuer-Dateien geladen (%lu ms)", GetTickCount() - g_hub_load_tick);
        /* Nachbereitung wie ccSceneAdvRoot nach dem Laden (0x86df10); alle nur einmalig wirksam:
           0x518150([0x21d7490]+0x228), Szenen-Verzeichnis 0x56e950([0x21d7490]+0x230) aus staParam
           (v13: ohne -> 0x56e980 findet die Szene nicht, Demo-Spieler ohne Gebiets-Lader, 0x153 haengt),
           0x579620 / 0x579600 (Verwalter +0x20f38 / +0x21048), 0x5756f0(Verwalter+0x338) */
        uint8_t *gm = *(uint8_t **)(g_base + 0x21d7490);
        void *p228 = NULL, *p230 = NULL;
        if (gm) { safe_read(gm + 0x228, &p228, 8); safe_read(gm + 0x230, &p230, 8); }
        if (p228) ((void (*)(void *))(g_base + 0x518150))(p228);
        if (p230) ((void (*)(void *))(g_base + 0x56e950))(p230);
        ((void (*)(void *))(g_base + 0x579620))(adv);
        ((void (*)(void *))(g_base + 0x579600))(adv);
        ((void (*)(void *))(g_base + 0x5756f0))(adv + 0x338);
        void *demo = p230 ? ((void *(*)(void *, const char *))(g_base + 0x56e980))(p230, NH_HUB_DEMO) : NULL;
        mlog("Ninja Heroes: Abenteuer eingerichtet, Szene \"%s\" im Verzeichnis: %p", NH_HUB_DEMO, demo);
        if (demo && nh_demo_start(mgr)) return;
    } else if (adv && GetTickCount() - g_hub_load_tick < 30000) {
        return;
    }
    mlog("Ninja Heroes: Hub konnte nicht starten - zurueck ins Hauptmenue");
    nh_set_stage(NH_OFF);
    if (mgr && ((int (*)(void *, int))(g_base + RVA_SCENE_IN_STACK))(mgr, SCENE_GAME_MODE_SELECT))
        ((void (*)(void *, int))(g_base + RVA_SCENE_BACK))(mgr, SCENE_GAME_MODE_SELECT);
}

/* ccSceneDemo Update: im Hub-Ablauf am End-Zustand zurueck ins Hauptmenue */
/* ---- Freilauf im Hub: Figur mit Tastatur/Controller durch das komplette Storm-4-Konoha bewegen ----
   Native Implementierungen der Szenen-Befehle (Lua-Huellen in 0xabf050):
   0x5b9c90(name, x, y, z, i, i) ccMoveDemoCast | 0x5b9e10(name, rx, ry, rz, i, i) ccMoveDemoCastDirection
   0x5bc070(name, datei, anim, i64 ueberblend) ccSetCastMotionWithInterpolation
   0x5b8580(auge xyz, ziel xyz, fov, roll) ccSetCameraByCoord | 0x5c3080(farbe, bilder, von, bis) ccSetFade
   Steuerung: WASD/Pfeile oder linker Stick laufen (Shift/leichter Stick: gehen), Q/E oder rechter Stick Kamera,
   v82: Rueck-Taste/Controller-Back verlassen den Hub nicht mehr (Startmenue -> Select -> Ja/Nein); Dreieck/T = Siegerpose.
   Boden, Waende und Kamera-Kollision: Storm-4-Daten (nh_col.h + generiertes nh_konoha_col.h, offline getestet).
   Kamera wie im Storm-4-Abenteuer: niedrig hinter der Figur, dreht beim Laufen langsam mit, rueckt vor Waenden heran.
   Blickrichtung/Drehung: Grad = atan2(dy, dx) (wie native Szenen, z. B. Kakashi/Sakura in ads_s010_sta_020). */
#include "nh_col.h"
typedef struct { DWORD packet; WORD buttons; BYTE lt, rt; SHORT lx, ly, rx, ry; } NhPad;
#define FL_PI 3.14159265f
/* Lauftempo je Kind = Fussweg am Boden in der (1.5x verlangsamten) Renn-Animation, gemessen mit Vorwaertskinematik
   (Hierarchie aus dem Clump, scratchpad stride2.py): Mittel aus linkem/rechtem Bodenkontakt in cm je Bild.
   v28: 6 war halb so schnell wie die Fuesse (Rutschen); v27: 12 bei 18-Bilder-Animation */
/* v29: 1.08 Wunsch "ganz leicht schneller" (RUN_SLOW 2.0). v46 (Test v45 "Rennanimation zu schnell, Fortbewegung zu
   langsam", Entscheidung "Tempo +30 %, Anim. -20 %"): 1.08 * 1.3 = 1.404, Animation RUN_SLOW 2.5 in build_hub.py */
#define FL_RUN_GAIN 1.404f
/* v74 1.3; v80 (Test v79: "Laufgeschwindigkeit Erwachsene +25 %, Animation -20 %"): RUN_SLOW 2.5 -> 3.125 in
   tools/adult_motion.py (Fussweg je Bild x0.8) -> 1.3 * 1.25 / 0.8 = 2.03125 (= v79-Tempo x1.25) */
#define FL_ADULT_GAIN 2.03125f
static float fl_run_speed(void) {
    static const struct { const char *code; float cm; } T[] = {
        {"1nrt", 10.8f}, {"1ssk", 11.2f}, {"1skr", 11.6f}, {"1sik", 11.4f}, {"1tyo", 9.3f}, {"1ino", 11.6f},
        {"1nej", 12.0f}, {"1roc", 12.2f}, {"1ten", 11.5f}, {"1kib", 10.8f}, {"1sin", 10.8f}, {"1hnt", 10.9f},
        {"1gar", 11.3f}, {"1knk", 11.5f}, {"1tmr", 12.2f}};
    for (size_t i = 0; i < sizeof T / sizeof T[0]; i++)
        if (!strcmp(g_hub_code, T[i].code)) return T[i].cm * FL_RUN_GAIN;
    for (int i = 0; i < NH_MOTION_N; i++) /* v74: Erwachsene - Fussweg ihres Revolution-Rennens, +30 % wie Kinder */
        if (!strcmp(nh_motion[i].code, g_hub_code) && nh_motion[i].run > 0.0f) return nh_motion[i].run * FL_ADULT_GAIN;
    return 11.0f * FL_RUN_GAIN;
}
#define FL_RUN fl_run_speed()
/* v46: Gehen + Sprint je Kind aus nh_motion_gen.h (build_hub.py misst den Fussweg am Boden):
   walk = Revolution-Gehen 1cmnwlk0 (umgebunden, WALK_SLOW 2.0), duel = kindeigene Duell-Renn-Animation <code>run1.
   Sprint (R2, Wunsch Test v45): Tempo = Duell-Rennen, mindestens 1.3 x Lauftempo. Chakra 8 s Sprint, 4 s Laden
   (Entscheidung), leer -> Sprint erst wieder bei vollem Chakra. */
static const NhMotion *fl_motion(void) {
    for (int i = 0; i < NH_MOTION_N; i++)
        if (!strcmp(nh_motion[i].code, g_hub_code)) return &nh_motion[i];
    return &nh_motion[0];
}
#define FL_WALK (fl_motion()->walk)
#define FL_SPRINT_S 8.0f /* Sekunden Sprint von vollem bis leerem Chakra */
#define FL_CHARGE_S 4.0f /* Sekunden Laden von leer bis voll */
/* v48 (Test v47: "Sprint zu langsam, Animation extrem schnell", Entscheidung "Anim 1/3, Tempo +30 %"): Animation
   <code>nhspr0 = Duell-Rennen 3x langsamer (build_hub.py SPRINT_SLOW), Tempo 1.3 x bisher (1nrt 23.5 -> 30.6 cm/Bild) */
#define FL_SPRINT_GAIN 1.3f
static float fl_sprint_speed(void) {
    float d = fl_motion()->duel, r = 1.3f * FL_RUN;
    return (d > r ? d : r) * FL_SPRINT_GAIN;
}
#define FL_TURN 18.0f          /* max. Drehung der Figur je Bild (Grad) */
/* v40 (Vergleichsbild Storm 4: Horizont ~21 % von oben, Fuesse ~62 %, Kopf ~40 %): flacher (~10° statt ~15°).
   v44 (Test v43: "Kamera viel zu weit entfernt"): 950 -> 600 cm, Neigung bleibt ~10° (Hoehe 205, Ziel 100) -> Horizont
   bleibt bei ~21 %, die Figur wird ~1,6x groesser. Muss zu build_hub.py CAM_EYE/CAM_TGT/CAM_FOV passen.
   v26-v39: 600 / 280 / 115, v40-v43: 950 / 260 / 90. */
#define FL_CAM_DIST 600.0f
#define FL_CAM_H 205.0f
#define FL_CAM_TH 100.0f
#define FL_CAM_FOV 58.0f      /* waagerecht (Bildhoehe ~35° wie Storm 4) */
#define FL_CAM_FOLLOW 0.02f
/* v82 (Nutzer: "Kamera auch nach oben oder unten schauen"): rechter Stick hoch/runter bzw. R/F neigt die Kamera um das
   Ziel (Abstand bleibt). Grundlage = bisherige Lage (Hoehe 205 bei 600 cm = 9,9 Grad von oben). Hoch = nach oben
   schauen (Kamera tiefer), Grenzen: fast waagerecht (-12 -> -2 Grad) bis steil von oben (+45 -> 55 Grad). */
#define FL_CAM_PITCH_MIN (-12.0f)
#define FL_CAM_PITCH_MAX 45.0f
#define FL_CAM_PITCH_SPD 1.6f
static struct {
    int inited, active, frames, moving, leaving, leave_frames, blocked;
    float x, y, z, vz, yaw, cam_yaw, cam_cur, cam_z;
    float chakra;      /* v46: Sprint-Chakra 0..1 */
    float eye[3], tgt[3]; /* v58: zuletzt gesetzte Kamera (Namensschild-Projektion) */
    int cam_set;
    int ck_lock;       /* v46: leer gelaufen -> gesperrt bis voll */
    int64_t ck_t, fps_t; /* v46: Zeitstempel (QPC) fuer Chakra und Bilder/s-Log */
    int placed;       /* v49: Tuer-Start - Figur steht (Skript hat die Figur angelegt) */
    float cam_pitch;  /* v82: Neigung gegenueber der Grundlage (Grad, + = steiler von oben) */
} g_fl;
/* Stage-Kennung wie im Spiel (0x127c020): CRC32 MSB-first, Start/Ende invertiert = Wert von CCD_STAGE_<name> */
static uint32_t nh_stage_id(const char *s) {
    uint32_t c = 0xFFFFFFFFu;
    for (; *s; s++) {
        c ^= (uint32_t)(uint8_t)*s << 24;
        for (int k = 0; k < 8; k++) c = (c & 0x80000000u) ? (c << 1) ^ 0x04C11DB7u : (c << 1);
    }
    return ~c;
}
/* Stand-Demo-Stage-Verwalter 0x610040() -> [+0x90] Stage-Instanz, Plaetze +0x150 (8 x Kennung), [+0x280] gesetzt */
static void nh_log_stage_slots(const char *when) {
    uint8_t *sm = ((uint8_t * (*)(void))(g_base + 0x610040))();
    uint8_t *inst = NULL;
    uint32_t ids[8] = {0};
    int32_t set = -1;
    if (sm) { safe_read(sm + 0x90, &inst, 8); safe_read(sm + 0x280, &set, 4); }
    if (inst) safe_read(inst + 0x150, ids, sizeof ids);
    mlog("Stage-Diagnose (%s): Verwalter %p Instanz %p gesetzt=%d Plaetze %08x %08x %08x %08x | Konoha=%08x", when, sm,
         inst, set, ids[0], ids[1], ids[2], ids[3], nh_stage_id("STAGE_SA70A_AREA90"));
}
static void wk_reset(void); /* v45: laufende Bewohner (weiter unten) */
/* v50 (Test v49: "beim Betreten des Ladens ist die Kamera an der falschen Position" - v49 hing 1,7 m schraeg ueber der
   Figur an der Tuerwand): Laden-Kamera aus dem Storm-4-Bild 2 des Nutzers ausgemessen (Punktzuordnung Bild <-> sa70g-
   Modell: Vase, Kartenschrank, 2 Zylinder, Lampe, Grammophon, 2 Kisten; Rest 7,9 px; Ueberlagerung passt inkl.
   Schriftrollen-Tisch, Pflanze, Gitter). Storm 4: Auge fest in der Nordost-Ecke (490, 14), 185 cm ueber dem Boden,
   FOV 47,6 waagerecht, Blick nach Suedwesten auf Theke und Verkaeuferin; Naruto steht im Bild bei (7, -485), 6° links
   der Bildmitte, Fuesse 10,5° unter der Bildmitte. Die Kamera bleibt stehen und schwenkt mit der Figur: Gier =
   Richtung zur Figur - 6°, Neigung so, dass die Fuesse immer 10,5° unter der Bildmitte liegen (an der Bild-Stelle genau
   das Storm-4-Bild). Nur in der Nordhaelfte (Figur noerdlich von y -485) rutscht das Auge an der Ostseite mit nach
   Sueden (0,6 x Weg), sonst stuende die grosse Pflanze (x 108..229, y -156..-20, bis 187 hoch) vor der Figur (fest:
   105 von 506 Pruefpunkten verdeckt, so: 0). Steuerung relativ zur Blickrichtung. Muss zu build_hub.py SHOP_CAM_*
   passen. */
#define SHOP_CAM_X      490.0f
#define SHOP_CAM_Y      14.0f
#define SHOP_CAM_H      185.0f
#define SHOP_CAM_FOV    47.6f
#define SHOP_CAM_YAWOFS (-6.0f)
#define SHOP_CAM_FEET   10.5f
#define SHOP_CAM_RAIL_Y0 (-485.0f)
#define SHOP_CAM_RAIL_K 0.6f
static void nbs_scene_reset(void); /* v64 */
static void fl_reset(void) {
    memset(&g_fl, 0, sizeof g_fl);
    g_fl.inited = 1;
    g_fl.x = 0; g_fl.y = 1000; g_fl.z = 0; g_fl.yaw = 90; g_fl.cam_yaw = 90; /* wie build_hub.py POS/START_YAW */
    g_fl.cam_cur = FL_CAM_DIST; g_fl.cam_z = 0;
    g_fl.chakra = 1.0f;
    col_use(g_area == AREA_SHOP ? COL_SET_SHOP : COL_SET_KONOHA);
    g_nb.state = 0;    /* v54: neue Szene */
    nbs_scene_reset(); /* v64: Stage wurde geleert -> stehende Herausforderer wieder hinstellen */
    op_scene_reset();  /* v88: Online-Spieler neu anlegen */
    if (g_nb.resume && g_area == AREA_KONOHA) { /* v54: zurueck vom Ninja-Battle-Kampf an dieselbe Stelle */
        g_fl.x = g_nb.x; g_fl.y = g_nb.y; g_fl.z = g_nb.z; g_fl.yaw = g_nb.yaw;
        g_fl.cam_yaw = g_nb.cam_yaw; g_fl.cam_z = g_fl.z;
        mlog("Ninja Heroes: Rueckkehr nach dem Kampf bei (%.0f, %.0f, %.0f), Blick %.0f, Kamera %.0f", g_fl.x, g_fl.y,
             g_fl.z, g_fl.yaw, g_fl.cam_yaw);
    } else if (g_area_door) { /* v49: Start an einer Tuer (Storm-4-Punkte ..._from_..., Blick von der Tuer weg) */
        float g;
        if (g_area == AREA_SHOP) {
            g_fl.x = NH_DOOR_SHOP_FROM_X; g_fl.y = NH_DOOR_SHOP_FROM_Y; g_fl.z = NH_DOOR_SHOP_FROM_Z; g_fl.yaw = NH_DOOR_SHOP_YAW;
        } else {
            g_fl.x = NH_DOOR_KONOHA_FROM_X; g_fl.y = NH_DOOR_KONOHA_FROM_Y; g_fl.z = NH_DOOR_KONOHA_FROM_Z;
            g_fl.yaw = NH_DOOR_KONOHA_YAW;
        }
        if (col_ground(g_fl.x, g_fl.y, g_fl.z + COL_STEP_UP, &g)) g_fl.z = g;
        g_fl.cam_yaw = g_fl.yaw; g_fl.cam_z = g_fl.z;
        mlog("Ninja Heroes: Start an der Tuer (%s) bei (%.0f, %.0f, %.0f), Blick %.0f", g_area == AREA_SHOP ? "Laden" : "Konoha",
             g_fl.x, g_fl.y, g_fl.z, g_fl.yaw);
    }
    wk_reset();
}
static int fl_focus(void) {
    DWORD pid = 0;
    HWND w = GetForegroundWindow();
    if (w) GetWindowThreadProcessId(w, &pid);
    return pid == GetCurrentProcessId();
}
static int key(int vk) { return (GetAsyncKeyState(vk) & 0x8000) != 0; }
static float fl_angdiff(float a, float b) { /* a - b in (-180, 180] */
    float d = fmodf(a - b, 360.0f);
    if (d > 180.0f) d -= 360.0f;
    if (d <= -180.0f) d += 360.0f;
    return d;
}
/* Bewegungen wie im Ninja-Welt-Turnier (Storm Revolution, siehe build_hub.py idle_file/run_file):
   0 stehen = kindeigene data/rpg/<code>bod1r.xfbin <code>nut0, 2 rennen = Konohamarus Lauf data/rpg/nh_<code>run.xfbin
   <code>nhrun0. v46: 1 gehen = Revolution-Gehen 1cmnwlk0 je Kind (data/rpg/nh_<code>wlk.xfbin, Test v45 "Animation fehlt
   bei leichtem Stick"), 3 sprinten = Duell-Rennen <code>run1 aus data/spc/<code>bod1c.xfbin (Wunsch: Wechsel von
   Ninja-Heroes-Rennen auf Duell-Rennen) */
static void fl_anim(int state) {
    char anim[32], file[48];
    if (state == 1) { snprintf(anim, sizeof anim, "%s", fl_motion()->walk_anm); snprintf(file, sizeof file, "%s", fl_motion()->walk_file); }
    else if (state == 3) { snprintf(anim, sizeof anim, "%s", fl_motion()->spr_anm); snprintf(file, sizeof file, "%s", fl_motion()->spr_file); }
    else if (state) { sprintf(anim, "%snhrun0", g_hub_code); sprintf(file, "data/rpg/nh_%srun.xfbin", g_hub_code); }
    else { sprintf(anim, "%snut0", g_hub_code); sprintf(file, "data/rpg/%sbod1r.xfbin", g_hub_code); }
    ((void (*)(const char *, const char *, const char *, int64_t))(g_base + 0x5bc070))(g_hub_code, file, anim, 6);
}
static int64_t fl_qpc(void) { LARGE_INTEGER n; QueryPerformanceCounter(&n); return n.QuadPart; }
static double fl_qpf(void) { LARGE_INTEGER f; QueryPerformanceFrequency(&f); return (double)f.QuadPart; }
/* v82 (Nutzer: Dreieck im Hub -> Kampf-Siegerpose der Figur; Select fuehrt nicht mehr ins Hauptmenue): Connections hat
   <code>win10 (Pose, ohne Schleife) + win11 (Halten, Schleife) bzw. win20/win21 in data/spc/<code>bod1c.xfbin, das laedt das
   Hub-Skript schon. Abwechselnd Variante 1/2 (falls vorhanden); nach der Laenge von winX0 (nh_win_gen.h, 30 Bilder/s,
   echte Zeit) die Halte-Schleife winX1. Laufen, Sprint, Menue oder Dreieck nochmal beenden die Pose. Tastatur: T. */
#include "nh_win_gen.h"
static struct { int st, var, prev, logged; int64_t t0; double len; } g_pose;
static void bgm_suche(int on);         /* v83: Track 03 waehrend der Pose */
static void sp_show(int on);           /* v83: "Suche Gegner" ueber der Figur */
#define RVA_SE_CANCEL 0x780460         /* v83: RequestPlaySE_Cancel = 0x934d40([0x21c8ca0], 0x14, 0, 0) */
static int g_se_cancel_n;
static int pose_find(const char *code) {
    for (int i = 0; i < NH_WIN_N; i++) if (!strcmp(nh_win[i].code, code)) return i;
    return -1;
}
static void pose_motion(const char *anm) {
    char file[40];
    snprintf(file, sizeof file, "data/spc/%sbod1c.xfbin", g_hub_code);
    ((void (*)(const char *, const char *, const char *, int64_t))(g_base + 0x5bc070))(g_hub_code, file, anm, 6);
}
/* v83 (Nutzer: "sobald man mit Dreieck eine Pose macht, Track 03 abspielen und ueber dem Spieler 'Suche Gegner'; beim
   Loslaufen/Abbrechen hoert die Musik auf, der Text verschwindet mit leichtem Uebergang, dazu ein Verlassen-Ton"; Wahl:
   Menue-Abbrechen-Ton, Schild wie das Namensschild). Ton nur beim Abbrechen durch den Spieler (Laufen, Dreieck). */
static void pose_stop(const char *why) {
    if (!g_pose.st) return;
    g_pose.st = 0;
    bgm_suche(0);
    sp_show(0);
    if (strcmp(why, "Menue")) {
        uint8_t *sm = NULL;
        if (safe_read(g_base + 0x21c8ca0, &sm, 8) && sm) { ((void (*)(void))(g_base + RVA_SE_CANCEL))(); g_se_cancel_n++; }
    }
    if (g_pose.logged < 20) { g_pose.logged++; mlog("Siegerpose: Ende (%s)", why); }
}
/* jedes Freilauf-Bild mit der Dreieck-Flanke; 1 = Pose laeuft (Figur steht) */
static int pose_step(int press, int standing) {
    if (g_pose.st && !standing) { pose_stop("Bewegung"); return 0; }
    if (press) {
        if (g_pose.st) { pose_stop("Dreieck"); return -1; } /* -1: Stehen neu setzen */
        if (!standing) return 0;
        int i = pose_find(g_hub_code);
        int w1 = i >= 0 ? nh_win[i].w1 : 0, w2 = i >= 0 ? nh_win[i].w2 : 0;
        if (!w1 && !w2) { if (g_pose.logged < 20) { g_pose.logged++; mlog("Siegerpose: %s hat keine Sieges-Animation", g_hub_code); } return 0; }
        int v = (g_pose.var == 1 && w2) || !w1 ? 2 : 1;
        g_pose.var = v;
        char anm[16];
        snprintf(anm, sizeof anm, "%swin%d0", g_hub_code, v);
        pose_motion(anm);
        g_pose.st = 1;
        bgm_suche(1);
        sp_show(1);
        g_pose.t0 = fl_qpc();
        g_pose.len = (v == 1 ? w1 : w2) / 30.0;
        if (g_pose.logged < 20) { g_pose.logged++; mlog("Siegerpose: %s (%.1f s), danach %swin%d1", anm, g_pose.len, g_hub_code, v); }
        return 1;
    }
    if (g_pose.st == 1 && (double)(fl_qpc() - g_pose.t0) / fl_qpf() >= g_pose.len) {
        char anm[16];
        snprintf(anm, sizeof anm, "%swin%d1", g_hub_code, g_pose.var);
        pose_motion(anm);
        g_pose.st = 2;
    }
    return g_pose.st != 0;
}
/* v46: Chakra nach echter Zeit (unabhaengig von der Bildrate) */
static void fl_chakra(int sprinting) {
    int64_t now = fl_qpc();
    float dt = g_fl.ck_t ? (float)((double)(now - g_fl.ck_t) / fl_qpf()) : 0.0f;
    g_fl.ck_t = now;
    if (dt < 0.0f) dt = 0.0f;
    if (dt > 0.1f) dt = 0.1f;
    if (sprinting) {
        g_fl.chakra -= dt / FL_SPRINT_S;
        if (g_fl.chakra <= 0.0f) {
            g_fl.chakra = 0.0f; g_fl.ck_lock = 1;
            mlog("Sprint: Chakra leer - Sprint erst wieder bei vollem Chakra");
        }
    } else if (g_fl.chakra < 1.0f) {
        g_fl.chakra += dt / FL_CHARGE_S;
        if (g_fl.chakra >= 1.0f) {
            g_fl.chakra = 1.0f;
            if (g_fl.ck_lock) mlog("Sprint: Chakra voll - Sprint wieder moeglich");
            g_fl.ck_lock = 0;
        }
    }
}
/* ---- Minimap: natives Storm-4-Flash map_sm.gfx (in Connections ohne Steuerklasse) ----
   EXE-Bausteine (ccUiFlash.cpp): Lader 0x72b8d0(name) -> Anfordern 0xc0fb10(lader, pfad, 0), geladen? 0xc0f9a0(lader,
   pfad); UI-Objekt 0x60 Byte, Basis-Ctor 0x72b060, Film 0x72b870(ui, &handle, pfad, 1, 4, 0) (handle -> 0xea5e70),
   AS-Aufruf 0x72c5d0(ui, pfad, objekt, funktion, ergebnis*, args*, n), Freigabe 0x72bb50(ui, pfad) + Vtable[0](ui, 1).
   GFx-Wert 0x30 Byte: +0/+8 = -1, +0x10 Objekt-Schnittstelle, +0x18 Typ (2 bool, 3 int, 5 Zahl, 6 Text), +0x20 Wert.
   map_sm.gfx ist per build_map_sm.py angepasst (kein geteiltes Konoha, Pfeil-Drehung direkt in Grad).
   Konoha (Storm-4-Tabelle sa70a): links oben (-30000, 54000), rechts unten (30000, -6000) -> Bild 1024² deckt 60000. */
#define MM_PATH "data/ui/flash/FLASH_PLAT/map_sm/map_sm.swf"
#define MM_OBJ "_root.all_nut"
/* Kartenbild: laedt die EXE nativ selbst vor (Tabelle 0x1886050, Storm-4-Stage -> Pfad), das Flash holt es dann aus dem
   Speicher (v30 ohne Vorladen: Rahmen + Pfeil da, Karte leer) */
#define MM_TEX "data/ui/flash/FLASH_PLAT/map_sm/tex_map/map_sa70a.xfbin"
#define ST_PATH "data/ui/flash/FLASH_PLAT/start_top/start_top.swf"
#define IT_PATH "data/ui/flash/FLASH_PLAT/start_item/start_item.swf" /* Item-Liste (v34) */
/* v52: Storm-4-"Ninja-Werkzeuge bearbeiten" (neue lose Datei start_nin4.gfx mit Importen shop_cm4/duel_ite4,
   build_ning_gfx.py) */
#define NG_PATH "data/ui/flash/FLASH_PLAT/start_ning/start_nin4.swf"
#define NG_PAD_BASE "_root.all_nut.all_ning.mc_palette_all.mc_palette.mc_item_base" /* v78 */
#define XH_PATH "data/ui/flash/FLASH_PLAT/xcmn_header/xcmn_header.swf" /* Kopfzeile "Hauptmenue" (v44) */
#define HUD_PATH "data/ui/flash/FLASH_PLAT/gauge_p/gauge_p.swf" /* Duell-Lebensanzeige (v46) */
/* v58: Namensschild des Ninja-Battle-Herausforderers (neue lose Datei, build_namepl_gfx.py) */
#define NP_PATH "data/ui/flash/FLASH_PLAT/xcmn_subtitle/nh_namepl.swf"
#define NP_PATH2 "data/ui/flash/FLASH_PLAT/xcmn_subtitle/nh_namepl2.swf" /* v66: zweiter Herausforderer (ein Film je Datei) */
#define NP_PATH3 "data/ui/flash/FLASH_PLAT/xcmn_subtitle/nh_namepl3.swf" /* v83: "Suche Gegner" ueber dem Spieler */
#define NP_OBJ "_root.all_nut.subtitle"
/* v64: Kampf-Anzeige Name/Rang/KP (neue lose Datei, build_gaugenet_gfx.py) */
#define BH_PATH "data/ui/flash/FLASH_PLAT/gauge_net/nh_gaugenet.swf"
/* v51: Storm-4-Ladenmenue + Kaufliste (neue lose Dateien shop_cm4.gfx / shop_lis4.gfx, build_shop_gfx.py) */
#define SH_CMN_PATH "data/ui/flash/FLASH_PLAT/shop_cmn/shop_cm4.swf"
#define SH_LIST_PATH "data/ui/flash/FLASH_PLAT/shop_list/shop_lis4.swf"
#define MM_LT_X -30000.0
#define MM_LT_Y 54000.0
#define MM_SPAN 60000.0
#define MM_ARROW_OFS 90.0f /* Pfeil-Drehung = MM_ARROW_OFS - Figur-Blick (Pfeil zeigt bei 0 nach oben) */
typedef struct { int64_t h0, h1; void *iface; int32_t type, pad; union { double d; const char *s; int64_t i; } v; int64_t aux; } GfxVal;
#define RVA_UI_INVOKE 0x72c5d0 /* AS-Aufruf (ui, pfad, objekt, funktion, ergebnis*, args*, n) */
#define RVA_UI_SET    0x72c850 /* v60: AS-Eigenschaft setzen (ui, pfad, objekt, name, wert*), wie 0x7f1450 "visible" */
static const struct { uint32_t rva; uint8_t b[6]; } MM_FUNCS[] = {
    {0x72b8d0, {0x40, 0x53, 0x48, 0x83, 0xec, 0x20}}, {0xc0fb10, {0x48, 0x89, 0x5c, 0x24, 0x20, 0x55}},
    {0xc0f9a0, {0x48, 0x89, 0x5c, 0x24, 0x08, 0x57}}, {0x72b060, {0x48, 0x89, 0x5c, 0x24, 0x18, 0x48}},
    {0x72b870, {0x40, 0x53, 0x48, 0x83, 0xec, 0x40}}, {0x72c5d0, {0x48, 0x89, 0x5c, 0x24, 0x08, 0x48}},
    {0x72bb50, {0x48, 0x89, 0x5c, 0x24, 0x18, 0x48}}, {0xea5e70, {0x40, 0x57, 0x48, 0x83, 0xec, 0x20}},
    /* ccUiFlashAdvStartTop: Ctor, Update, Init, Schliessen, Dtor */
    {0x732810, {0x40, 0x53, 0x48, 0x83, 0xec, 0x20}}, {0x7332e0, {0x48, 0x89, 0x5c, 0x24, 0x08, 0x57}},
    {0x732c60, {0x48, 0x89, 0x5c, 0x24, 0x10, 0x48}}, {0x732be0, {0x40, 0x53, 0x48, 0x83, 0xec, 0x20}},
    {0x732920, {0x48, 0x89, 0x5c, 0x24, 0x08, 0x57}}};
static struct { int ok_checked, ok, state, tries, closed; void *loader; uint8_t *ui; } g_mm; /* closed: v46 Menue */
static int g_dt_hooked; /* v60: 0x72c5d0 hat den Kampfvorgaben-Haken (Original-Bytes vorher geprueft) */
static int g_mm_nocheck; /* nur Offline-Test (nachgebaute Funktionen statt EXE-Code) */ /* state 0 aus, 1 angefordert, 2 Film, 3 laeuft */
static void gv(GfxVal *g, int type) { memset(g, 0, sizeof *g); g->h0 = g->h1 = -1; g->type = type; }
static void gv_num(GfxVal *g, double d) { gv(g, 5); g->v.d = d; }
static void gv_bool(GfxVal *g, int b) { gv(g, 2); g->v.i = b ? 1 : 0; }
static void gv_str(GfxVal *g, const char *s) { gv(g, 6); g->v.s = s; }
static void mm_call(const char *fn, GfxVal *args, int n, GfxVal *res) {
    ((void (*)(void *, const char *, const char *, const char *, void *, void *, int))(g_base + 0x72c5d0))(
        g_mm.ui, MM_PATH, MM_OBJ, fn, res, args, n);
}
static void mm_request(void) { /* Hub-Zustand Load: Datei anfordern (Lader bleibt fuer spaetere Hub-Besuche bestehen) */
    if (!g_mm.ok_checked && g_mm_nocheck) g_mm.ok_checked = g_mm.ok = 1;
    if (!g_mm.ok_checked) {
        g_mm.ok_checked = 1; g_mm.ok = 1;
        for (size_t i = 0; i < sizeof MM_FUNCS / sizeof MM_FUNCS[0]; i++)
            if (!(g_dt_hooked && MM_FUNCS[i].rva == RVA_UI_INVOKE) && memcmp(g_base + MM_FUNCS[i].rva, MM_FUNCS[i].b, 6)) {
                g_mm.ok = 0;
                mlog("Minimap: EXE-Funktion %x passt nicht - Minimap aus", MM_FUNCS[i].rva);
            }
    }
    if (!g_mm.ok || g_mm.state) return;
    if (!g_mm.loader) g_mm.loader = ((void *(*)(const char *))(g_base + 0x72b8d0))("NinjaHeroesMiniMap");
    if (!g_mm.loader) { mlog("Minimap: kein Lader"); return; }
    ((void (*)(void *, const char *, int))(g_base + 0xc0fb10))(g_mm.loader, MM_PATH, 0);
    ((void (*)(void *, const char *, int))(g_base + 0xc0fb10))(g_mm.loader, MM_TEX, 0);
    ((void (*)(void *, const char *, int))(g_base + 0xc0fb10))(g_mm.loader, ST_PATH, 0);
    ((void (*)(void *, const char *, int))(g_base + 0xc0fb10))(g_mm.loader, IT_PATH, 0);
    ((void (*)(void *, const char *, int))(g_base + 0xc0fb10))(g_mm.loader, XH_PATH, 0);
    ((void (*)(void *, const char *, int))(g_base + 0xc0fb10))(g_mm.loader, HUD_PATH, 0);
    ((void (*)(void *, const char *, int))(g_base + 0xc0fb10))(g_mm.loader, SH_CMN_PATH, 0);  /* v51 */
    ((void (*)(void *, const char *, int))(g_base + 0xc0fb10))(g_mm.loader, SH_LIST_PATH, 0); /* v51 */
    ((void (*)(void *, const char *, int))(g_base + 0xc0fb10))(g_mm.loader, NG_PATH, 0);      /* v52 */
    ((void (*)(void *, const char *, int))(g_base + 0xc0fb10))(g_mm.loader, NP_PATH, 0);      /* v58 */
    ((void (*)(void *, const char *, int))(g_base + 0xc0fb10))(g_mm.loader, NP_PATH2, 0);     /* v66 */
    ((void (*)(void *, const char *, int))(g_base + 0xc0fb10))(g_mm.loader, NP_PATH3, 0);     /* v83 */
    ((void (*)(void *, const char *, int))(g_base + 0xc0fb10))(g_mm.loader, BH_PATH, 0);      /* v64 */
    op_np_request();                                                                         /* v88 */
    g_mm.state = 1; g_mm.tries = 0;
    mlog("Minimap: %s angefordert (Lader %p)", MM_PATH, g_mm.loader);
}
static void mm_free(void) {
    if (g_mm.ui) {
        ((void (*)(void *, const char *))(g_base + 0x72bb50))(g_mm.ui, MM_PATH);
        void (**vt)(void *, int) = *(void (***)(void *, int))g_mm.ui;
        vt[0](g_mm.ui, 1);
        mlog("Minimap: entfernt");
    }
    g_mm.ui = NULL;
    g_mm.state = 0;
    g_mm.closed = 0;
}
static void mm_update(int show, float x, float y, float yaw) {
    if (g_mm.state == 1 && show) {
        int (*loaded)(void *, const char *) = (int (*)(void *, const char *))(g_base + 0xc0f9a0);
        /* v32: nicht mehr auf MM_TEX warten (die Datei fehlte in Connections ganz -> v31 ohne Minimap). Das Bild liegt
           jetzt im Patch-Archiv; map_sm laedt es mit RequestLoadMiniMap selbst, MM_TEX ist nur Vorab-Laden. */
        if (!loaded(g_mm.loader, MM_PATH)) {
            if (++g_mm.tries == 600) mlog("Minimap: Datei nach 10 s noch nicht geladen");
            return;
        }
        mlog("Minimap: Kartenbild %s", loaded(g_mm.loader, MM_TEX) ? "geladen" : "noch nicht geladen");
        uint8_t *ui = ((uint8_t *(*)(size_t, const char *, int))(g_base + RVA_GAME_ALLOC))(0x60, "ninjaheroes.c", __LINE__);
        if (!ui) { g_mm.state = 0; return; }
        memset(ui, 0, 0x60);
        ((void (*)(void *))(g_base + 0x72b060))(ui);
        void *h = NULL;
        ((void *(*)(void *, void **, const char *, int, int, int))(g_base + 0x72b870))(ui, &h, MM_PATH, 1, 4, 0);
        mlog("Minimap: Film angelegt (UI %p, Film %p)", ui, h);
        if (h) ((void (*)(void *))(g_base + 0xea5e70))(h);
        g_mm.ui = ui; g_mm.state = 2; g_mm.tries = 0;
        return;
    }
    if (g_mm.state == 2) { /* warten, bis _root.all_nut existiert (GetSelect liefert dann eine Zahl) */
        GfxVal r, a[2];
        gv(&r, 0);
        mm_call("GetSelect", NULL, 0, &r);
        int t = r.type & 0x8f;
        ((void (*)(void *))(g_base + 0x106500))(&r);
        if (t == 0) {
            if (++g_mm.tries == 300) { mlog("Minimap: _root.all_nut antwortet nicht - Minimap aus"); mm_free(); g_mm.state = 9; }
            return;
        }
        gv_num(&a[0], MM_LT_X); gv_num(&a[1], MM_LT_Y); mm_call("SetStageLtPos", a, 2, NULL);
        gv_num(&a[0], MM_SPAN * 1.41421356237); mm_call("SetStageLt2RbLength", a, 1, NULL); /* Bild-Diagonale/Laenge */
        gv_bool(&a[0], 1); mm_call("SetXRightVector", a, 1, NULL);
        gv_bool(&a[0], 1); mm_call("SetYDownVector", a, 1, NULL);
        gv_str(&a[0], "map_sa70a"); mm_call("RequestLoadMiniMap", a, 1, NULL);
        g_mm.state = 3;
        mlog("Minimap: Konoha-Karte angefordert (nach %d Bildern)", g_mm.tries);
    }
    if (g_mm.state == 3) {
        GfxVal a[2];
        gv_num(&a[0], x); gv_num(&a[1], y); mm_call("SetPlayerPos", a, 2, NULL);
        gv_num(&a[0], MM_ARROW_OFS - yaw); gv_num(&a[1], 0); mm_call("SetPlayerDirc", a, 2, NULL);
        /* v68 Nutzer: Leiste unten links (Schriftrolle + "T", all_quest) weg - Groesse 0 (die Animationen setzen nur
           Alpha); die Wolke "C" oben rechts entfernt build_map_sm.py */
        static const char *const sc[2] = {"scaleX", "scaleY"};
        for (int i = 0; i < 2; i++) {
            gv_num(&a[0], 0.0);
            ((void (*)(void *, const char *, const char *, const char *, void *))(g_base + RVA_UI_SET))(g_mm.ui, MM_PATH,
                "_root.all_nut.all_quest", sc[i], &a[0]);
        }
    }
}
/* v46 (Test v45: "Minimap muss beim Pausenmenue auch geschlossen werden"): eigene map_sm-Animationen wie beim
   Kartenwechsel - RequestClose (out_s/back_s), RequestOpen (in_s; OnUpdate/CheckChangeAnm stellt die Alphas wieder her) */
static void mm_menu(int open) {
    if (g_mm.state != 3 || open == g_mm.closed) return;
    mm_call(open ? "RequestClose" : "RequestOpen", NULL, 0, NULL);
    g_mm.closed = open;
    mlog("Minimap: %s (Menue %s)", open ? "RequestClose" : "RequestOpen", open ? "offen" : "zu");
}
/* ---- Startmenue: natives Storm-4-Abenteuer-Startmenue ccUiFlashAdvStartTop (start_top.swf, Klasse noch in der EXE,
   aber ohne Aufrufer). Objekt: Ctor 0x732810 (Basis 0x72b060, +0x50 Rueckruf-Objekt), Vtable [3] Update 0x7332e0,
   [4] Init 0x732c60(obj, auswahl, oberste, ohne_hilfetext), [5] Schliessen 0x732be0, [0] Dtor 0x732920.
   Rueckruf-Objekt [obj+0x50]: +0x10 GetSelect, +0x14 Get/SetDispTop, +0x18 SetNext (gewaehlter Punkt, sonst -1),
   +0x1c SetClosed (Abbrechen-Animation fertig), +0x24 IsOpenMemory, +0x28 IsOpenShinobi50 (beide 0 -> ausgeblendet,
   wie gewuenscht: keine Erinnerungen), +0x38 Ergebnis "Zurueck zum Hauptmenue" (Select-Taste -> natives Ja/Nein-Fenster
   advsystem_000, Ja -> 0). Liste ohne die beiden: eventcheck_000, item_list_003, item_list_000, collection_000,
   advStartMenu_015. Oeffnen: Controller-Start oder Tab. */
static struct { uint8_t *obj; int prev, sel, top, reopen; } g_st;
/* v75b: Flash-Rueckruf IsOpenMemory (0x732ad4 cmp [rbx+0x24],0 / setne dl) liest schon waehrend Init -> fest auf 1
   (ccUiFlashAdvStartTop hat in Connections keinen anderen Nutzer) */
#define RVA_ST_ISOPENMEM 0x732ad4
static const uint8_t ORIG_ST_ISOPENMEM[7] = {0x83, 0x7b, 0x24, 0x00, 0x0f, 0x95, 0xc2};
static int g_st_mem_patched;
static void st_close(void) {
    if (!g_st.obj) return;
    void **vt = *(void ***)g_st.obj;
    ((void (*)(void *))vt[5])(g_st.obj);
    ((void (*)(void *, int))vt[0])(g_st.obj, 1);
    g_st.obj = NULL;
    if (g_msg_scope & NH_MSG_START) nh_msg_scope(0);
    mlog("Startmenue: geschlossen");
}
/* ==== Item-Liste (v34): natives Storm-4-Item-Menue start_item.swf ====
   Szene 343 ccSceneAdvStartMenuItemList ist in Connections ein Stummel (Select-Zustand = ret), die Steuerklasse fuer
   start_item fehlt. Das Flash holt alle Daten ueber Function-Variablen auf _root.all_nut - die setzen wir wie
   ccUiFlashAdvStartTop::Init (0x732c60): Film-Knoten aus [ui+0x30] (std::map, Schluessel 0x127c020(swf-Pfad), Wert
   +0x30) -> Objekt 0xea5d40(film, &val, "_root.all_nut") -> je Name Funktionswert 0xea5d00(film, &val, Handler,
   Index) -> SetMember (Objekt-Interface vt[5]). Handler: vt[0] Dtor, vt[1] Call(this, p): p+0 Rueckgabe, p+0x20
   Argumente (je 0x30), p+0x28 Anzahl, p+0x30 Index. Rueckgabe Zahl 0x10d7c0(ret, double), Text 0x1a6780(ret, str).
   Objekt-Interface (Scaleform 4): vt[2] Release, vt[4] GetMember, vt[5] SetMember(data, name, &val, isDispObj),
   vt[12] GetElement(data, i, &val).
   Texte (v43): Connections hat die Storm-4-Itemtexte nicht (Test v42: alles leer) -> Namen, Beschreibungen und
   Ueberschriften stehen als Storm-4-Texte (deutsch) in nh_items_gen.h (build_items.py, Regeln wie NSUNS4.exe).
   Items/Ryo in der Ninja-Heroes-Speicherdatei (item.<ID>=n, ryo=n, startpaket=1). */
#include "nh_items_gen.h"
#define IT_DISP 7 /* DISP_ITEM_NUM */
static int g_inv[NH_ITEM_COUNT], g_ryo, g_inv_loaded;
/* v71 Menue "Ninjas": Karten + Erwacht je Pool-Figur (gleiche Reihenfolge wie nb_pool) */
#include "nh_nb_pool_gen.h"
#include "nh_ninjas_gen.h"
#define NJ_CARDS_NEED 40
static const char NJ_TEST_CARDS_CODE[] = "2itc"; /* v73 Testhilfe; "" = aus */
/* v74 (Nutzer: "alle spielbaren"): Ninjas-Liste = nb_pool[] (Herausforderer) + nj_extra[] (weitere Figuren der
   Connections-Auswahl, nh_ninjas_gen.h). Index i < NB_POOL_N = Pool, sonst nj_extra[i - NB_POOL_N]. */
#define NJ_ALL_N (NB_POOL_N + NJ_EXTRA_N)
static int g_nj_cards[NJ_ALL_N], g_nj_awake[NJ_ALL_N];
static const char *nj_code(int i) { return i < NB_POOL_N ? nb_pool[i].code : nj_extra[i - NB_POOL_N].code; }
static const char *nj_name(int i) { return i < NB_POOL_N ? nb_pool[i].name : nj_extra[i - NB_POOL_N].name; }
static int nj_id(int i) { return i < NB_POOL_N ? nb_pool[i].id : nj_extra[i - NB_POOL_N].id; }
static const char *nj_icon_of(int i) { return i < NB_POOL_N ? nj_icon[i] : nj_extra[i - NB_POOL_N].icon; }
/* v72 Team-Formation: Figur-ID + Kostuem je Platz (0 Anfuehrer, 1/2 Hilfscharaktere); ID 0 = leer
   (Anfuehrer 0 = Hub-Figur wie bisher). Speicherdatei team.<k>=<id>:<kostuem> */
static int g_team_id[3], g_team_cos[3];
/* v74 (Nutzer: Anpassungen im Kampf): ganzer Team-Platz (0x70 Byte) wie die Auswahl ihn fuellt - Setter 0x94cde0
   schreibt nur +0/+4/+8/+0x18/+0x1c/+0x20/+0x28, der Rest (Anpassungen) kommt so mit. Speicherdatei teamraw.<k>=hex */
#define TEAM_SLOT 0x70
static uint8_t g_team_raw[3][TEAM_SLOT];
static int g_team_raw_ok[3];
static int nj_find(const char *code) {
    for (int i = 0; i < NJ_ALL_N; i++) if (!strcmp(nj_code(i), code)) return i;
    return -1;
}
/* Nutzer: "Alle Kinder-Figuren" sind von Anfang an erwacht (Startauswahl = Kinder-Roster) */
static int nj_is_kid(int i) {
    static const char *const kids[] = {"1nrt", "1ssk", "1skr", "1roc", "1nej", "1hnt", "1gar", "1ten",
                                       "1ino", "1sik", "1tyo", "1kib", "1sin", "1tmr", "1knk"};
    for (size_t k = 0; k < sizeof kids / sizeof kids[0]; k++) if (!strcmp(nj_code(i), kids[k])) return 1;
    return 0;
}
static int nj_awake(int i) { return i >= 0 && i < NJ_ALL_N && (g_nj_awake[i] || nj_is_kid(i)); }
static int nj_ready(int i) { return i >= 0 && i < NJ_ALL_N && !nj_awake(i) && g_nj_cards[i] >= NJ_CARDS_NEED; }
/* Reiter wie die Item-Liste: 1 alle (Erwachen nur hier - nur Reiter 1 kennt "Benutzen"), 2 erwacht, 3 nicht erwacht.
   Reihenfolge: bereit zum Erwachen, erwacht, Rest (je in Pool-Reihenfolge) */
static int nj_in_tab(int tab, int i) { return tab == 1 || (tab == 2 ? nj_awake(i) : !nj_awake(i)); }
static int nj_order(int i) { return nj_ready(i) ? 0 : nj_awake(i) ? 1 : 2; }
static int nj_nth(int tab, int k) {
    for (int o = 0; o < 3; o++)
        for (int i = 0; i < NJ_ALL_N; i++)
            if (nj_order(i) == o && nj_in_tab(tab, i) && k-- == 0) return i;
    return -1;
}
static int nj_count(int tab) {
    int n = 0;
    for (int i = 0; i < NJ_ALL_N; i++) n += nj_in_tab(tab, i);
    return n;
}
static int g_kp; /* v64: eigene Online-Kampfpunkte (Ninja Battles), Speicherdatei kp= */
static int nb_rank_of_kp(int kp);
static int g_nb_fights, g_nb_wins, g_nb_ryo_won; /* v65: Speicherdatei kampf.anzahl / kampf.siege / kampf.ryo */
/* v52: Ninja-Werkzeuge-Palette wie Storm 4 (4 Plaetze: 0 oben, 1 unten, 2 links, 3 rechts), NH_ITEMS-Index, -1 = leer;
   Speicherdatei palette.<Platz>=<Item-ID> */
#define NG_PAL 4
static int g_pal[NG_PAL] = {-1, -1, -1, -1};
static int nh_save_path(char *path) {
    GetModuleFileNameA(NULL, path, MAX_PATH);
    char *slash = strrchr(path, '\\');
    if (!slash) return 0;
    strcpy(slash + 1, "ninjaheroes_save.txt");
    return 1;
}
static int inv_find(const char *id) {
    for (int i = 0; i < NH_ITEM_COUNT; i++)
        if (!strcmp(NH_ITEMS[i].id, id)) return i;
    return -1;
}
static void inv_save(void) {
    char path[MAX_PATH], tmp[MAX_PATH + 8], line[256];
    if (!nh_save_path(path)) return;
    snprintf(tmp, sizeof tmp, "%s.neu", path);
    FILE *in = fopen(path, "r"), *out = fopen(tmp, "w");
    if (!out) { if (in) fclose(in); return; }
    if (in) {
        while (fgets(line, sizeof line, in))
            if (strncmp(line, "item.", 5) && strncmp(line, "ryo=", 4) && strncmp(line, "startpaket=", 11) &&
                strncmp(line, "palette.", 8) && strncmp(line, "kp=", 3) && strncmp(line, "kampf.", 6) &&
                strncmp(line, "karten.", 7) && strncmp(line, "erwacht.", 8) && strncmp(line, "team", 4)) /* v84: auch teamraw. (wurde verdoppelt) */
                fputs(line, out);
        fclose(in);
    }
    fprintf(out, "startpaket=1\nryo=%d\nkp=%d\nkampf.anzahl=%d\nkampf.siege=%d\nkampf.ryo=%d\n", g_ryo, g_kp,
            g_nb_fights, g_nb_wins, g_nb_ryo_won);
    for (int i = 0; i < NH_ITEM_COUNT; i++)
        if (g_inv[i] > 0) fprintf(out, "item.%s=%d\n", NH_ITEMS[i].id, g_inv[i]);
    for (int s = 0; s < NG_PAL; s++)
        if (g_pal[s] >= 0) fprintf(out, "palette.%d=%s\n", s, NH_ITEMS[g_pal[s]].id);
    for (int i = 0; i < NJ_ALL_N; i++) { /* v71, v74 alle */
        if (g_nj_cards[i] > 0) fprintf(out, "karten.%s=%d\n", nj_code(i), g_nj_cards[i]);
        if (g_nj_awake[i]) fprintf(out, "erwacht.%s=1\n", nj_code(i));
    }
    for (int k = 0; k < 3; k++) /* v72 */
        if (g_team_id[k] > 0) {
            fprintf(out, "team.%d=%d:%d\n", k, g_team_id[k], g_team_cos[k]);
            if (g_team_raw_ok[k]) { /* v74 */
                fprintf(out, "teamraw.%d=", k);
                for (int b = 0; b < TEAM_SLOT; b++) fprintf(out, "%02x", g_team_raw[k][b]);
                fprintf(out, "\n");
            }
        }
    fclose(out);
    if (!MoveFileExA(tmp, path, MOVEFILE_REPLACE_EXISTING)) mlog("Items: Speichern fehlgeschlagen (%lu)", GetLastError());
}
/* Startpaket (Entscheidung 06.12.: ein paar Items + etwas Ryo beim ersten Hub-Start) */
static const struct { const char *id; int n; } NH_START_PACK[] = {
    {"BATTLE_ITEM76", 3}, {"BATTLE_ITEM77", 1}, {"EXPEND_ITEM_036", 1}, {"COSTUME_MATERIAL_001", 2}};
#define NH_START_RYO 1000
static void inv_load(void) {
    char path[MAX_PATH], line[256], id[128];
    int pack = 0, v, t1, t2;
    if (g_inv_loaded || !nh_save_path(path)) return;
    g_inv_loaded = 1;
    memset(g_inv, 0, sizeof g_inv);
    g_ryo = 0;
    g_kp = 0;
    g_nb_fights = g_nb_wins = g_nb_ryo_won = 0;
    for (int s = 0; s < NG_PAL; s++) g_pal[s] = -1;
    memset(g_nj_cards, 0, sizeof g_nj_cards);
    memset(g_nj_awake, 0, sizeof g_nj_awake);
    memset(g_team_id, 0, sizeof g_team_id);
    memset(g_team_cos, 0, sizeof g_team_cos);
    memset(g_team_raw_ok, 0, sizeof g_team_raw_ok);
    FILE *f = fopen(path, "r");
    if (f) {
        while (fgets(line, sizeof line, f)) {
            if (sscanf(line, "item.%127[^=]=%d", id, &v) == 2) { int i = inv_find(id); if (i >= 0) g_inv[i] = v; }
            else if (sscanf(line, "ryo=%d", &v) == 1) g_ryo = v;
            else if (sscanf(line, "kp=%d", &v) == 1) g_kp = v < 0 ? 0 : v;
            else if (sscanf(line, "kampf.anzahl=%d", &v) == 1) g_nb_fights = v;
            else if (sscanf(line, "kampf.siege=%d", &v) == 1) g_nb_wins = v;
            else if (sscanf(line, "kampf.ryo=%d", &v) == 1) g_nb_ryo_won = v;
            else if (sscanf(line, "startpaket=%d", &v) == 1) pack = v;
            else if (sscanf(line, "palette.%d=%127[^\r\n]", &v, id) == 2 && v >= 0 && v < NG_PAL) g_pal[v] = inv_find(id);
            else if (sscanf(line, "karten.%127[^=]=%d", id, &v) == 2) { int i = nj_find(id); if (i >= 0) g_nj_cards[i] = v < 0 ? 0 : v; }
            else if (sscanf(line, "erwacht.%127[^=]=%d", id, &v) == 2) { int i = nj_find(id); if (i >= 0) g_nj_awake[i] = v != 0; }
            else if (!strncmp(line, "teamraw.", 8) && line[8] >= '0' && line[8] <= '2' && line[9] == '=') { /* v74 */
                int k = line[8] - '0', b = 0;
                unsigned x;
                for (; b < TEAM_SLOT && sscanf(line + 10 + 2 * b, "%2x", &x) == 1; b++) g_team_raw[k][b] = (uint8_t)x;
                g_team_raw_ok[k] = b == TEAM_SLOT;
            }
            else if (sscanf(line, "team.%d=%d:%d", &v, &t1, &t2) == 3 && v >= 0 && v < 3 && t1 > 0 && t2 >= 0 && t2 < 64) {
                g_team_id[v] = t1; g_team_cos[v] = t2; /* v72 */
            }
        }
        fclose(f);
    }
    for (int s = 0; s < NG_PAL; s++) { /* nur besessene Kampf-Items, jedes hoechstens einmal (wie Storm 4) */
        int i = g_pal[s], dup = 0;
        for (int t = 0; t < s; t++) dup |= i >= 0 && g_pal[t] == i;
        if (i >= 0 && (NH_ITEMS[i].tab != 0 || g_inv[i] <= 0 || dup)) g_pal[s] = -1;
    }
    if (!pack) {
        for (size_t k = 0; k < sizeof NH_START_PACK / sizeof NH_START_PACK[0]; k++) {
            int i = inv_find(NH_START_PACK[k].id);
            if (i >= 0) g_inv[i] += NH_START_PACK[k].n;
        }
        g_ryo += NH_START_RYO;
        inv_save();
        mlog("Items: Startpaket vergeben (%d Ryo)", NH_START_RYO);
    }
    if (NJ_TEST_CARDS_CODE[0]) { /* v73 Testhilfe (Nutzer): immer 40 Itachi-Karten, um Erwachen + Spielen zu pruefen */
        int i = nj_find(NJ_TEST_CARDS_CODE);
        if (i >= 0 && g_nj_cards[i] < NJ_CARDS_NEED) {
            g_nj_cards[i] = NJ_CARDS_NEED;
            mlog("Test: %s auf %d Karten gesetzt", NJ_TEST_CARDS_CODE, NJ_CARDS_NEED);
        }
    }
    int n = 0;
    for (int i = 0; i < NH_ITEM_COUNT; i++) n += g_inv[i] > 0;
    mlog("Items: %d verschiedene Items, %d Ryo", n, g_ryo);
}
/* k-tes besessene Item im Reiter (1 Gebrauch, 2 Wertvoll, 3 Material), -1 = keins */
static int inv_nth(int tab, int k) {
    for (int i = 0; i < NH_ITEM_COUNT; i++)
        if (NH_ITEMS[i].tab == tab && g_inv[i] > 0 && k-- == 0) return i;
    return -1;
}
static int inv_count(int tab) {
    int n = 0;
    for (int i = 0; i < NH_ITEM_COUNT; i++) n += NH_ITEMS[i].tab == tab && g_inv[i] > 0;
    return n;
}
static void gv_free(GfxVal *g) { ((void (*)(void *))(g_base + 0x106500))(g); }
static void *ui_movie(uint8_t *ui, const char *path) { /* wie 0x72c5d0: Film-Knoten zum Pfad */
    uint32_t h = ((uint32_t (*)(const char *))(g_base + 0x127c020))(path);
    uint8_t *head = *(uint8_t **)(ui + 0x30);
    if (!head) return NULL;
    uint8_t *n = *(uint8_t **)(head + 8), *res = head;
    while (!n[0x19]) {
        if (n[0x24] && *(uint32_t *)(n + 0x20) < h) n = *(uint8_t **)(n + 0x10);
        else { res = n; n = *(uint8_t **)n; }
    }
    if (res[0x19] || (res[0x24] && h < *(uint32_t *)(res + 0x20))) return NULL;
    return *(void **)(res + 0x30);
}
static int gv_isobj(const GfxVal *g) { int t = g->type & 0x8f; return t >= 8 && t <= 11; }
static int obj_set(GfxVal *obj, const char *name, GfxVal *val) {
    void **vt = *(void ***)obj->iface;
    return ((char (*)(void *, void *, const char *, GfxVal *, char))vt[5])(obj->iface, (void *)obj->v.i, name, val,
                                                                            (obj->type & 0x8f) == 10) != 0;
}
/* v36-Diagnose: GetMember (vt[4]) -> Typ des Members, Zeichenkette in buf */
static int obj_peek(GfxVal *obj, const char *name, char *buf, size_t n) {
    void **vt = *(void ***)obj->iface;
    GfxVal r;
    gv(&r, 0);
    buf[0] = 0;
    char ok = ((char (*)(void *, void *, const char *, GfxVal *, char))vt[4])(obj->iface, (void *)obj->v.i, name, &r,
                                                                             (obj->type & 0x8f) == 10);
    int t = ok ? r.type : -1;
    if (ok && (r.type & 0x8f) == 6 && r.v.s) snprintf(buf, n, "%s", (r.type & 0x40) ? *(const char *const *)r.v.s : r.v.s);
    else if (ok && (r.type & 0x8f) == 2) snprintf(buf, n, "%s", r.v.i & 0xff ? "true" : "false");
    else if (ok && (r.type & 0x8f) == 3) snprintf(buf, n, "%d", (int)(int32_t)r.v.i);
    else if (ok && (r.type & 0x8f) == 5) snprintf(buf, n, "%g", r.v.d);
    if (ok) gv_free(&r);
    return t;
}
static void obj_set_num(GfxVal *o, const char *n, double d) { GfxVal v; gv_num(&v, d); obj_set(o, n, &v); }
static void obj_set_str(GfxVal *o, const char *n, const char *s) { GfxVal v; gv_str(&v, s); obj_set(o, n, &v); }
static void obj_set_bool(GfxVal *o, const char *n, int b) { GfxVal v; gv_bool(&v, b); obj_set(o, n, &v); }
static int gv_int(const GfxVal *g) { /* Zahl/Ganzzahl/Wahrheitswert aus einem Flash-Argument */
    int t = g->type & 0x8f;
    if (t == 5) return (int)g->v.d;
    if (t == 2) return (int)(g->v.i & 0xff);
    return (int)(int32_t)g->v.i;
}
static void obj_set_int(GfxVal *o, const char *n, int i) { GfxVal v; gv(&v, 3); v.v.i = i; obj_set(o, n, &v); }
static void obj_set_null(GfxVal *o, const char *n) { GfxVal v; gv(&v, 1); obj_set(o, n, &v); } /* v52 */
static int arr_get(GfxVal *a, int i, GfxVal *out) {
    void **vt = *(void ***)a->iface;
    gv(out, 0);
    /* v41: GetElement = vt[12] (+0x60) wie nativ 0x785c17; v34-v40 riefen vt[11] -> Absturz 0xe5c8da/dd */
    return ((char (*)(void *, void *, unsigned, GfxVal *))vt[12])(a->iface, (void *)a->v.i, (unsigned)i, out) &&
           gv_isobj(out);
}
static int arr_set(GfxVal *a, int i, GfxVal *v) { /* v53: SetElement = vt[13] (+0x68) wie nativ 0x797aee */
    void **vt = *(void ***)a->iface;
    return ((char (*)(void *, void *, unsigned, GfxVal *))vt[13])(a->iface, (void *)a->v.i, (unsigned)i, v) != 0;
}

static const char *const IT_FN[] = {"GetWindowStringItem", "GetWindowStringPossNum", "GetListStringUseItem",
    "GetListStringImpItem", "GetListStringMatItem", "GetUseItemNum", "GetUseItemData", "GetImpItemNum",
    "GetImpItemData", "GetMatItemNum", "GetMatItemData", "GetItemIconData", "SetDecide", "SetSelectItemIndex",
    "SetClosed", "SetNewStateOff", "SetSelectMode", "SetErrorEnter"};
#define IT_FN_N ((int)(sizeof IT_FN / sizeof IT_FN[0]))
static struct { uint8_t *ui; int state, tries, closed, mode, called, rows, kind, decide, sel, nj, err; } g_it; /* v71 kind 1 = Ninjas */ /* called: Bit je Rueckruf (Log beim 1. Aufruf) */ /* state 0 zu, 1 Film, 2 laeuft */ /* rows: v43 Zeilen-Diagnose im naechsten Bild */
static void it_fill(int tab, GfxVal *args, unsigned argc) { /* Get*ItemData(start, m_ItemInfo) */
    if (argc < 2 || !gv_isobj(&args[1])) return;
    int start = (args[0].type & 0x8f) == 5 ? (int)args[0].v.d : (int)(int32_t)args[0].v.i;
    int n = IT_DISP; /* m_ItemInfo hat immer DISP_ITEM_NUM (7) Eintraege; keine Groessenabfrage (Index unbelegt) */
    mlog("Items: it_fill Reiter %d ab %d, Feld %d Eintraege (Typ %x)", tab, start, n, args[1].type);
    for (int j = 0; j < n && j < IT_DISP; j++) {
        GfxVal e;
        if (!arr_get(&args[1], j, &e)) { mlog("Items:   %d: kein Objekt", j); continue; }
        int i = inv_nth(tab, start + j);
        if (i >= 0) {
            /* v43: Storm-4-Texte aus nh_items_gen.h (Connections kennt die Schluessel nicht) */
            const char *nm = NH_ITEMS[i].name, *ds = NH_ITEMS[i].desc;
            mlog("Items:   %d: Typ %x, %s '%.40s' x%d, Bild '%s'%s (%u Zeichen Beschreibung)", j, e.type, NH_ITEMS[i].id, nm,
                 g_inv[i], NH_ITEMS[i].icon, NH_ITEMS[i].file[0] ? " (Datei)" : "", (unsigned)strlen(ds));
            obj_set_num(&e, "itemId", i);
            obj_set_str(&e, "itemName", nm);
            obj_set_num(&e, "itemNum", g_inv[i]);
            obj_set_str(&e, "itemIconLabelName", NH_ITEMS[i].icon);
            obj_set_str(&e, "itemDescription", ds);
            obj_set_bool(&e, "isFileName", NH_ITEMS[i].file[0] != 0);
        } else {
            obj_set_num(&e, "itemId", -1);
            obj_set_str(&e, "itemName", "");
            obj_set_num(&e, "itemNum", 0);
            obj_set_str(&e, "itemIconLabelName", "none");
            obj_set_str(&e, "itemDescription", "");
            obj_set_bool(&e, "isFileName", 0);
        }
        obj_set_bool(&e, "isNew", 0);
        obj_set_bool(&e, "isUse", 0); /* Benutzen im Hub (noch) nicht */
        gv_free(&e);
    }
    mlog("Items: it_fill fertig");
}
/* v71 Menue "Ninjas" (Nutzerwahl "Liste wie Item-Liste"): Zeile = Figur, Anzahl = Karten, Symbol = Connections-Portraet
   charicon_s (tools/nh_ninjas.py), "NEU" = bereit zum Erwachen, Benutzen (nur Reiter 1) = Erwachen */
static void nj_fill(int tab, GfxVal *args, unsigned argc) {
    if (argc < 2 || !gv_isobj(&args[1])) return;
    int start = gv_int(&args[0]);
    for (int j = 0; j < IT_DISP; j++) {
        GfxVal e;
        if (!arr_get(&args[1], j, &e)) continue;
        int i = nj_nth(tab, start + j);
        char ds[320];
        if (i >= 0) {
            int c = g_nj_cards[i];
            if (nj_awake(i))
                snprintf(ds, sizeof ds, "<color red>Erwacht</color>. Diesen Ninja kannst du unter <color red>Team-Formation</color> "
                         "ausw\303\244hlen und spielen. Karten: %d", c);
            else if (nj_ready(i))
                snprintf(ds, sizeof ds, "<color red>Bereit zum Erwachen!</color> Best\303\244tige, um diesen Ninja mit "
                         "<color red>%d Karten</color> zu erwecken. Karten: %d/%d", NJ_CARDS_NEED, c, NJ_CARDS_NEED);
            else
                snprintf(ds, sizeof ds, "Noch nicht erwacht. Karten: <color red>%d/%d</color>. Karten gibt es f\303\274r Siege mit "
                         "<color red>Rang A oder S</color> gegen diesen Ninja in Ninja Battles.", c, NJ_CARDS_NEED);
            obj_set_num(&e, "itemId", i);
            obj_set_str(&e, "itemName", nj_name(i));
            obj_set_num(&e, "itemNum", c);
            obj_set_str(&e, "itemIconLabelName", nj_icon_of(i)[0] ? nj_icon_of(i) : "none");
            obj_set_str(&e, "itemDescription", ds);
            obj_set_bool(&e, "isFileName", nj_icon_of(i)[0] != 0);
            obj_set_bool(&e, "isNew", nj_ready(i));
            obj_set_bool(&e, "isUse", tab == 1 && nj_ready(i));
        } else {
            obj_set_num(&e, "itemId", -1);
            obj_set_str(&e, "itemName", "");
            obj_set_num(&e, "itemNum", 0);
            obj_set_str(&e, "itemIconLabelName", "none");
            obj_set_str(&e, "itemDescription", "");
            obj_set_bool(&e, "isFileName", 0);
            obj_set_bool(&e, "isNew", 0);
            obj_set_bool(&e, "isUse", 0);
        }
        gv_free(&e);
    }
}
static void nj_icons(GfxVal *args, unsigned argc) {
    if (argc < 2 || !gv_isobj(&args[1])) return;
    int tab = gv_int(&args[0]), n = nj_count(tab);
    for (int j = 0; j < n; j++) {
        GfxVal e;
        if (!arr_get(&args[1], j, &e)) continue;
        int i = nj_nth(tab, j);
        obj_set_num(&e, "itemId", i);
        if (i >= 0 && nj_icon_of(i)[0]) {
            obj_set_str(&e, "itemIconName", nj_icon_of(i));
            obj_set_bool(&e, "isFileName", 1);
        }
        gv_free(&e);
    }
}
static void it_icons(GfxVal *args, unsigned argc) { /* GetItemIconData(mode, m_itemLoader) */
    if (argc < 2 || !gv_isobj(&args[1])) return;
    int tab = (args[0].type & 0x8f) == 5 ? (int)args[0].v.d : (int)(int32_t)args[0].v.i;
    int n = inv_count(tab); /* m_itemLoader hat m_itemNum (= unser Get*ItemNum) Eintraege */
    mlog("Items: GetItemIconData Reiter %d, %d Lader", tab, n);
    for (int j = 0; j < n; j++) {
        GfxVal e;
        if (!arr_get(&args[1], j, &e)) continue;
        int i = inv_nth(tab, j);
        obj_set_num(&e, "itemId", i);
        if (i >= 0 && NH_ITEMS[i].file[0]) {
            obj_set_str(&e, "itemIconName", NH_ITEMS[i].file);
            obj_set_bool(&e, "isFileName", 1);
        }
        gv_free(&e);
    }
    g_it.rows = 1; /* danach laufen LoadItemIcon + UpdataBar -> im naechsten Bild Zeilen pruefen */
}
/* v43-Diagnose: Zustand der ersten Zeilen nach UpdataBar (Test v42: "es fehlen alle Items") */
static void it_rows(void) {
    void *film = ui_movie(g_it.ui, IT_PATH);
    if (!film) return;
    for (int k = 0; k < 3; k++) {
        static const char *const SUB[] = {"", ".mc_item"};
        char path[96], b1[64], b2[64];
        for (int s = 0; s < 2; s++) {
            GfxVal o;
            gv(&o, 0);
            snprintf(path, sizeof path, "_root.all_nut.all_item.mc_bar_0%d%s", k, SUB[s]);
            ((void (*)(void *, GfxVal *, const char *))(g_base + 0xea5d40))(film, &o, path);
            int t1 = -2, t2 = -2;
            b1[0] = b2[0] = 0;
            if (gv_isobj(&o)) { t1 = obj_peek(&o, "visible", b1, sizeof b1); t2 = obj_peek(&o, "currentLabel", b2, sizeof b2); }
            mlog("Items: Zeile %d%s: Typ %x, visible %s (Typ %x), Bild '%s' (Typ %x)", k, SUB[s], o.type, b1, t1, b2, t2);
            gv_free(&o);
        }
    }
}
static void it_call(void *self, uint8_t *p) {
    (void)self;
    GfxVal *ret = *(GfxVal **)p, *args = *(GfxVal **)(p + 0x20);
    unsigned argc = *(uint32_t *)(p + 0x28);
    int idx = (int)*(intptr_t *)(p + 0x30);
    void (*num)(GfxVal *, double) = (void (*)(GfxVal *, double))(g_base + 0x10d7c0);
    void (*str)(GfxVal *, const char *) = (void (*)(GfxVal *, const char *))(g_base + 0x1a6780);
    int a0 = argc && args ? ((args[0].type & 0x8f) == 5 ? (int)args[0].v.d : (int)(int32_t)args[0].v.i) : 0;
    if (idx >= 0 && idx < IT_FN_N && !(g_it.called & (1 << idx))) {
        g_it.called |= 1 << idx;
        mlog("Items: Flash ruft %s (%u Argumente, Typ %x)", IT_FN[idx], argc, argc && args ? args[0].type : 0);
    }
    switch (idx) {
    /* v43: Ueberschriften wie Storm 4 (0x62e11b): item_list_012, shop_035, shop_117, item_list_023, c_bat_633 -
       Storm-4-Texte fest (Connections hat shop_117/c_bat_633 nicht -> Reiter waren in v42 leer) */
    case 0: if (ret) str(ret, g_it.kind ? "Ninjas" : NH_TXT_ITEM); break; /* "Items" */
    case 1: if (ret) str(ret, g_it.kind ? "Karten" : NH_TXT_NUM); break;  /* "Anzahl" */
    case 2: if (ret) str(ret, g_it.kind ? "Alle Ninjas" : NH_TXT_USE); break;  /* "Verbrauchs-Item" */
    case 3: if (ret) str(ret, g_it.kind ? "Erwacht" : NH_TXT_IMP); break;  /* "Schluesselitem" */
    case 4: if (ret) str(ret, g_it.kind ? "Nicht erwacht" : NH_TXT_MAT); break;  /* "Ninja-Schatz" */
    case 5: case 7: case 9: if (ret) num(ret, g_it.kind ? nj_count((idx - 3) / 2) : inv_count((idx - 3) / 2)); break;
    case 6: case 8: case 10:
        if (g_it.kind) nj_fill((idx - 4) / 2, args, argc);
        else it_fill((idx - 4) / 2, args, argc);
        break;
    case 11: if (g_it.kind) nj_icons(args, argc); else it_icons(args, argc); break;
    case 12: if (g_it.kind && a0) g_it.decide = 1; break; /* v71 SetDecide(true): Erwachen */
    case 13: g_it.sel = a0; break;                         /* SetSelectItemIndex */
    case 14: g_it.closed = 1; break;
    case 16: g_it.mode = a0; break;
    case 17: if (a0) { g_it.err = 1; mlog("Items: Reiter leer"); } break; /* v79: Steuerung im naechsten Bild wieder an */
    default: break;
    }
    if (idx >= 5 && idx <= 11) mlog("Items: Rueckruf %s zurueck", IT_FN[idx]);
}
static void it_dtor(void *self, unsigned flags) { (void)self; (void)flags; }
static void *g_it_vt[2] = {(void *)it_dtor, (void *)it_call};
static struct { void **vt; volatile int32_t rc, pad; uint8_t rest[0x38]; } g_it_handler = {g_it_vt, 0x40000000, 0, {0}};

static int it_register(void) {
    void *film = ui_movie(g_it.ui, IT_PATH);
    if (!film) return 0;
    GfxVal obj;
    gv(&obj, 0);
    ((void (*)(void *, GfxVal *, const char *))(g_base + 0xea5d40))(film, &obj, "_root.all_nut");
    if (!gv_isobj(&obj)) { gv_free(&obj); return 0; }
    int ok = 0, ft = 0;
    for (int i = 0; i < IT_FN_N; i++) {
        GfxVal fv;
        gv(&fv, 0);
        ((void (*)(void *, GfxVal *, void *, void *))(g_base + 0xea5d00))(film, &fv, &g_it_handler, (void *)(intptr_t)i);
        if (!i) ft = fv.type;
        ok += obj_set(&obj, IT_FN[i], &fv);
        gv_free(&fv);
    }
    char b[64];
    int t = obj_peek(&obj, "GetListStringUseItem", b, sizeof b);
    mlog("Items: SetMember %d/%d ok, Funktionswert Typ %x, all_nut Typ %x, zurueckgelesen Typ %x (Handler-Ref %d)",
         ok, IT_FN_N, ft, obj.type, t, (int)g_it_handler.rc);
    gv_free(&obj);
    return 1;
}
static void it_diag(const char *when) { /* v36: Zustand von all_nut ins Log */
    void *film = ui_movie(g_it.ui, IT_PATH);
    if (!film) return;
    GfxVal obj, li;
    gv(&obj, 0); gv(&li, 0);
    ((void (*)(void *, GfxVal *, const char *))(g_base + 0xea5d40))(film, &obj, "_root.all_nut");
    ((void (*)(void *, GfxVal *, const char *))(g_base + 0xea5d40))(film, &li, "_root.all_nut.all_list.mc_list_03");
    if (gv_isobj(&obj)) {
        char b1[64], b2[64], b3[64], b4[64];
        int t1 = obj_peek(&obj, "m_inputPad", b1, sizeof b1), t2 = obj_peek(&obj, "m_useItemString", b2, sizeof b2);
        int t3 = obj_peek(&obj, "m_mode", b3, sizeof b3), t4 = gv_isobj(&li) ? obj_peek(&li, "visible", b4, sizeof b4) : -2;
        if (t4 == -2) b4[0] = 0;
        mlog("Items: %s: m_inputPad Typ %x, m_useItemString Typ %x '%s', m_mode Typ %x %s, mc_list_03.visible Typ %x %s",
             when, t1, t2, b2, t3, b3, t4, b4);
    }
    static const char *const TXT[] = {"_root.all_nut.all_list.mc_list_00.txt_list.mc_txt.txt",
        "_root.all_nut.all_list.mc_cursol_t", "_root.all_nut.all_item.mc_title.mc_txt_own.txt_own.mc_txt.txt"};
    for (int k = 0; k < 3; k++) {
        GfxVal tf;
        gv(&tf, 0);
        ((void (*)(void *, GfxVal *, const char *))(g_base + 0xea5d40))(film, &tf, TXT[k]);
        char b[96] = "";
        int t = gv_isobj(&tf) ? obj_peek(&tf, k == 1 ? "visible" : "text", b, sizeof b) : -2;
        mlog("Items: %s: %s Typ %x (%s) '%s'", when, TXT[k] + 14, tf.type, k == 1 ? "visible" : "text", t >= 0 ? b : "-");
        gv_free(&tf);
    }
    gv_free(&li);
    gv_free(&obj);
}
static uint8_t *g_nj_dlg; /* v71: Ja/Nein-Fenster "erwecken?" */
static void bgm_ninjas(int on); /* v73 */
static void it_free(void) {
    if (g_it.kind == 1) bgm_ninjas(0); /* v73 */
    if (g_nj_dlg) { nh_dialog_free(g_nj_dlg); g_nj_dlg = NULL; nh_msg_scope(0); }
    if (g_it.ui) {
        ((void (*)(void *, const char *))(g_base + 0x72bb50))(g_it.ui, IT_PATH);
        void **vt = *(void ***)g_it.ui;
        ((void (*)(void *, int))vt[0])(g_it.ui, 1);
        mlog("Items: Item-Liste geschlossen");
    }
    memset(&g_it, 0, sizeof g_it);
}
static int it_open(void) {
    if (!g_mm.loader || !((int (*)(void *, const char *))(g_base + 0xc0f9a0))(g_mm.loader, IT_PATH)) {
        mlog("Items: start_item.swf noch nicht geladen");
        return 0;
    }
    inv_load();
    uint8_t *ui = ((uint8_t *(*)(size_t, const char *, int))(g_base + RVA_GAME_ALLOC))(0x60, "ninjaheroes.c", __LINE__);
    if (!ui) return 0;
    memset(ui, 0, 0x60);
    ((void (*)(void *))(g_base + 0x72b060))(ui);
    void *h = NULL;
    ((void *(*)(void *, void **, const char *, int, int, int))(g_base + 0x72b870))(ui, &h, IT_PATH, 1, 4, 0);
    if (h) ((void (*)(void *))(g_base + 0xea5e70))(h);
    g_it.ui = ui; g_it.state = 1; g_it.tries = 0; g_it.closed = 0;
    mlog("Items: Item-Liste angelegt (UI %p)", ui);
    return 1;
}
static void it_as(const char *fn) {
    ((void (*)(void *, const char *, const char *, const char *, void *, void *, int))(g_base + 0x72c5d0))(
        g_it.ui, IT_PATH, "_root.all_nut", fn, NULL, NULL, 0);
}
/* nach dem Fenster: Liste neu lesen (UpdataUseItem holt Anzahl + Zeilen neu), Tastenhilfe + Steuerung wieder an */
static void nj_list_refresh(void) {
    it_as("UpdataUseItem");
    it_as("SetUpKeyHelp");
    it_as("EnablePad");
}
static void nj_decide_step(void) {
    if (!g_nj_dlg) {
        int i = nj_nth(1, g_it.sel);
        g_it.nj = i;
        if (!nj_ready(i)) { g_it.decide = 0; nj_list_refresh(); return; }
        snprintf(g_nj_ask_txt, sizeof g_nj_ask_txt, "M\303\266chtest du %s mit %d Karten erwecken?", nj_name(i),
                 NJ_CARDS_NEED);
        nh_msg_scope(NH_MSG_NINJA); /* vor dem Anlegen: 0x813160 holt die Texte sofort */
        g_nj_dlg = nh_dialog_open("nh_nj_ask");
        if (!g_nj_dlg) { nh_msg_scope(0); g_it.decide = 0; nj_list_refresh(); mlog("Ninjas: Fenster nicht angelegt"); }
        else mlog("Ninjas: Frage Erwachen %s (%d Karten)", nj_code(i), g_nj_cards[i]);
        return;
    }
    if (*(int32_t *)(g_nj_dlg + 0x1d4) != 3) return;
    int r = *(int32_t *)(g_nj_dlg + 0x1d0), i = g_it.nj;
    nh_dialog_free(g_nj_dlg);
    g_nj_dlg = NULL;
    nh_msg_scope(0);
    if (r == 0 && nj_ready(i)) {
        g_nj_cards[i] -= NJ_CARDS_NEED;
        g_nj_awake[i] = 1;
        inv_save();
        mlog("Ninjas: %s erwacht (%d Karten uebrig)", nj_code(i), g_nj_cards[i]);
    } else mlog("Ninjas: Erwachen abgelehnt (%d)", r);
    g_it.decide = 0;
    nj_list_refresh();
}
/* v71: Menue "Ninjas" = Item-Liste mit eigenen Rueckrufen */
static int it_open(void);
static int nj_open(void) {
    g_it.kind = 1;
    if (it_open()) {
        mlog("Ninjas: Liste geoeffnet (%d Figuren, %d erwacht)", nj_count(1), nj_count(2));
        bgm_ninjas(1); /* v73 */
        return 1;
    }
    g_it.kind = 0;
    return 0;
}
/* v71 Test (Bild): Portraets "zu gross" - charicon_s ist 128 px, Item-Symbole 98 px; dmy_item (anm_bar) hat 0.8.
   Im Menue "Ninjas" jedes Bild auf NJ_ICON_SCALE (~67 px, Zeile 77 px) setzen (Zeitleiste setzt es nicht zurueck,
   aber neue Zeilen-Bilder koennen kommen - billig) */
#define NJ_ICON_SCALE 0.52
static void nj_icon_scale(void) {
    char obj[64];
    for (int k = 0; k < IT_DISP; k++) {
        snprintf(obj, sizeof obj, "_root.all_nut.all_item.mc_bar_0%d.dmy_item", k);
        GfxVal v;
        gv_num(&v, NJ_ICON_SCALE);
        ((void (*)(void *, const char *, const char *, const char *, void *))(g_base + RVA_UI_SET))(g_it.ui, IT_PATH, obj, "scaleX", &v);
        gv_num(&v, NJ_ICON_SCALE);
        ((void (*)(void *, const char *, const char *, const char *, void *))(g_base + RVA_UI_SET))(g_it.ui, IT_PATH, obj, "scaleY", &v);
    }
}
/* 1 = Item-Liste offen (Figur steht), 0 = zu */
static int it_step(void) {
    if (!g_it.state) return 0;
    if (g_it.state == 1) {
        /* v35: erst wenn die Kinder von all_nut stehen (all_list, all_item) - sonst bricht Initialize beim ersten
           getChildByName ab und alles bleibt Platzhalter (Test v34: "4.xxxx"/"W"). Mindestens 2 Bilder warten. */
        void *film = ui_movie(g_it.ui, IT_PATH);
        int ready = 0;
        if (film && g_it.tries >= 2) {
            GfxVal c;
            gv(&c, 0);
            ((void (*)(void *, GfxVal *, const char *))(g_base + 0xea5d40))(film, &c, "_root.all_nut.all_list");
            ready = gv_isobj(&c);
            gv_free(&c);
        }
        if (!ready) {
            if (++g_it.tries == 300) { mlog("Items: _root.all_nut.all_list nicht gefunden - Item-Liste zu"); it_free(); return 0; }
            return 1;
        }
        if (it_register()) {
            GfxVal pr;
            gv(&pr, 0);
            ((void (*)(void *, const char *, const char *, const char *, void *, void *, int))(g_base + 0x72c5d0))(
                g_it.ui, IT_PATH, "_root.all_nut", "GetListStringUseItem", &pr, NULL, 0);
            mlog("Items: Probeaufruf GetListStringUseItem -> Typ %x", pr.type);
            g_it.called = 0; /* v37: Aufrufe aus Initialize erneut loggen */
            gv_free(&pr);
            it_diag("vor Initialize");
            GfxVal a;
            gv_num(&a, 0); /* CCD_ADV_START_MENU */
            ((void (*)(void *, const char *, const char *, const char *, void *, void *, int))(g_base + 0x72c5d0))(
                g_it.ui, IT_PATH, "_root.all_nut", "Initialize", NULL, &a, 1);
            g_it.state = 2;
            mlog("Items: %d Funktionen gesetzt, Initialize(0) (nach %d Bildern)", IT_FN_N, g_it.tries);
            it_diag("nach Initialize");
        } else if (++g_it.tries == 300) {
            mlog("Items: _root.all_nut nicht gefunden - Item-Liste zu");
            it_free();
            return 0;
        }
        return 1;
    }
    /* v79 Nutzer (Test v78): "Schluesselitem" (leer) -> nichts geht mehr. start_item.CtrlSelectList bei 0 Eintraegen:
       SetErrorEnter(true), SetDecide(true), DisablePad() - Storm 4 schaltet die Steuerung nach seiner Meldung wieder
       ein; bei uns fehlte das. Wie nj_list_refresh: Tastenhilfe + Steuerung zurueck (Reiterwahl bleibt). */
    if (g_it.err) {
        g_it.err = 0;
        if (g_it.kind) g_it.decide = 0;
        it_as("SetUpKeyHelp");
        it_as("EnablePad");
        mlog("Items: leerer Reiter - Steuerung wieder an");
        return 1;
    }
    if (g_it.decide) { nj_decide_step(); return 1; } /* v71 */
    if (g_it.closed) { it_free(); g_st.reopen = 1; return 0; } /* wie Storm 4: zurueck ins Startmenue */
    if (g_it.rows) { g_it.rows = 0; it_rows(); }
    if (g_it.kind == 1) nj_icon_scale(); /* v71 */
    return 1;
}
/* ==== v52: Ninja-Werkzeuge bearbeiten (Storm-4-start_ning, Startmenue-Punkt 1; Nutzerwahl "Ninja-Werkzeuge (S4)") ====
   Storm-4-Steuerung (NSUNS4.exe, Abbild s4img.bin): Init 0x633d78 - Film (1, 4), all_nut-Funktionen in dieser
   Reihenfolge, Rueckruf 0x632c3c; Kopfzeile Initialize(0) + Text-Titel 28 + In; Initialize(m_IsRightEnterKey).
     0 GetWindowStringItem    MSG_NinjaTool "Ninja-Werkzeuge"
     1 GetWindowStringPossNum battle_045 - deutsch leer (Storm 4 und Connections; Nutzer: leer lassen)
     2 GetItemNum             Zahl der Listeneintraege
     3 GetPaletteItemData(m_PaletteInfo)    0x6334bb: 4 Plaetze itemId/itemName (Text, leer = null), itemNum,
                                            itemIconFileName
     4 UpdataPaletteItemData(m_PaletteInfo) 0x63316a: liest die 4 Plaetze zurueck, paletteNo der Liste neu, speichert
                                            sofort (0x6341c0) - das Flash ruft danach GetItemData erneut
     5 GetItemData(start, m_ItemInfo)       0x632d08: min(7, Anzahl) Eintraege ab start - itemId (Text = Item-ID),
                                            itemName, itemNum (Ganzzahl), itemIconFileName, itemDescription,
                                            paletteNo (Ganzzahl, Platz 0-3; kein Platz = -1, v79)
     6 SetClosed(true)        nach der Schliessen-Animation (Storm 4: Kopfzeile Out) -> zurueck ins Startmenue
   Liste wie 0x633b18: nur besessene Kampf-Items (Art 0). Symbol: Kampf-Items = Nachrichtenschluessel (c_bat_*),
   das Flash laedt ../duel_item/<name>.xfbin (liegt in Connections' data3/platform1). Das Flash tauscht Plaetze selbst
   (SetUpPalette: Item schon auf einem anderen Platz -> der bekommt den alten Inhalt). */
#define NG_DISP 7
#define XH_TITLE_NING 29 /* Connections-Text-Titel item_list_003 (siehe RVA_XH_TITLE_TXT) */
/* v79 Nutzer (Bild Test v78): Steuerkreuz neben JEDER Zeile. UpdataBar vergleicht paletteNo mit "pushbyte 255" - AVM2
   pushbyte ist vorzeichenbehaftet = -1. 255 passte nie -> mc_btn sichtbar mit altem Bild. "kein Platz" = -1. */
#define NG_NONE (-1)
#define NG_TXT_ITEM "Ninja-Werkzeuge"
#define NG_TXT_NUM ""
static const char *const NG_FN[] = {"GetWindowStringItem", "GetWindowStringPossNum", "GetItemNum", "GetPaletteItemData",
    "UpdataPaletteItemData", "GetItemData", "SetClosed"};
#define NG_FN_N ((int)(sizeof NG_FN / sizeof NG_FN[0]))
static struct { uint8_t *ui; int state, tries, closed, saves; unsigned called; } g_ng; /* state 0 zu, 1 Film, 2 laeuft */
static void xh_in_text(int title);
static int ng_slot_of(int i) {
    for (int s = 0; s < NG_PAL; s++)
        if (i >= 0 && g_pal[s] == i) return s;
    return NG_NONE;
}
static void ng_fill(GfxVal *args, unsigned argc) { /* GetItemData(start, m_ItemInfo) */
    if (argc < 2 || !gv_isobj(&args[1])) return;
    int start = gv_int(&args[0]), n = inv_count(0), m = n < NG_DISP ? n : NG_DISP;
    for (int j = 0; j < m; j++) {
        GfxVal e;
        if (!arr_get(&args[1], j, &e)) continue;
        int i = inv_nth(0, start + j);
        obj_set_str(&e, "itemId", i >= 0 ? NH_ITEMS[i].id : "");
        obj_set_str(&e, "itemName", i >= 0 ? NH_ITEMS[i].name : "");
        obj_set_int(&e, "itemNum", i >= 0 ? g_inv[i] : 0);
        if (i >= 0) obj_set_str(&e, "itemIconFileName", NH_ITEMS[i].key);
        else obj_set_null(&e, "itemIconFileName");
        obj_set_str(&e, "itemDescription", i >= 0 ? NH_ITEMS[i].desc : "");
        obj_set_int(&e, "paletteNo", ng_slot_of(i));
        gv_free(&e);
    }
}
static void ng_pal_fill(GfxVal *args, unsigned argc) { /* GetPaletteItemData(m_PaletteInfo) */
    if (argc < 1 || !gv_isobj(&args[0])) return;
    for (int s = 0; s < NG_PAL; s++) {
        GfxVal e;
        if (!arr_get(&args[0], s, &e)) continue;
        int i = g_pal[s];
        if (i >= 0) {
            obj_set_str(&e, "itemId", NH_ITEMS[i].id);
            obj_set_str(&e, "itemName", NH_ITEMS[i].name);
            obj_set_int(&e, "itemNum", g_inv[i]);
            obj_set_str(&e, "itemIconFileName", NH_ITEMS[i].key);
        } else {
            obj_set_null(&e, "itemId");
            obj_set_null(&e, "itemName");
            obj_set_int(&e, "itemNum", 0);
            obj_set_null(&e, "itemIconFileName");
        }
        gv_free(&e);
    }
}
static void ng_pal_take(GfxVal *args, unsigned argc) { /* UpdataPaletteItemData(m_PaletteInfo): Plaetze uebernehmen */
    if (argc < 1 || !gv_isobj(&args[0])) return;
    int pal[NG_PAL];
    for (int s = 0; s < NG_PAL; s++) {
        GfxVal e;
        char id[128];
        pal[s] = g_pal[s];
        if (!arr_get(&args[0], s, &e)) continue;
        int t = obj_peek(&e, "itemId", id, sizeof id), i = (t & 0x8f) == 6 && id[0] ? inv_find(id) : -1;
        if (i >= 0 && (NH_ITEMS[i].tab != 0 || g_inv[i] <= 0)) i = -1; /* nur besessene Kampf-Items */
        for (int u = 0; u < s; u++)
            if (i >= 0 && pal[u] == i) i = -1; /* jedes Item hoechstens einmal */
        pal[s] = i;
        gv_free(&e);
    }
    if (memcmp(pal, g_pal, sizeof pal)) {
        memcpy(g_pal, pal, sizeof pal);
        inv_save();
        g_ng.saves++;
    }
    mlog("Werkzeuge: Palette oben %s, unten %s, links %s, rechts %s", g_pal[0] >= 0 ? NH_ITEMS[g_pal[0]].id : "-",
         g_pal[1] >= 0 ? NH_ITEMS[g_pal[1]].id : "-", g_pal[2] >= 0 ? NH_ITEMS[g_pal[2]].id : "-",
         g_pal[3] >= 0 ? NH_ITEMS[g_pal[3]].id : "-");
}
static void ng_call(void *self, uint8_t *p) {
    (void)self;
    GfxVal *ret = *(GfxVal **)p, *args = *(GfxVal **)(p + 0x20);
    unsigned argc = *(uint32_t *)(p + 0x28);
    int idx = (int)*(intptr_t *)(p + 0x30);
    void (*num)(GfxVal *, double) = (void (*)(GfxVal *, double))(g_base + 0x10d7c0);
    void (*str)(GfxVal *, const char *) = (void (*)(GfxVal *, const char *))(g_base + 0x1a6780);
    int a0 = argc && args ? gv_int(&args[0]) : 0;
    if (idx >= 0 && idx < NG_FN_N && !(g_ng.called & (1u << idx))) {
        g_ng.called |= 1u << idx;
        mlog("Werkzeuge: Flash ruft %s (%u Argumente, %d)", NG_FN[idx], argc, a0);
    }
    switch (idx) {
    case 0: if (ret) str(ret, NG_TXT_ITEM); break;
    case 1: if (ret) str(ret, NG_TXT_NUM); break;
    case 2: if (ret) num(ret, inv_count(0)); break;
    case 3: ng_pal_fill(args, argc); break;
    case 4: ng_pal_take(args, argc); break;
    case 5: ng_fill(args, argc); break;
    case 6: if (a0) g_ng.closed = 1; break;
    default: break;
    }
}
static void ng_dtor(void *self, unsigned flags) { (void)self; (void)flags; }
static void *g_ng_vt[2] = {(void *)ng_dtor, (void *)ng_call};
static struct { void **vt; volatile int32_t rc, pad; uint8_t rest[0x38]; } g_ng_handler = {g_ng_vt, 0x40000000, 0, {0}};
static int ng_register(void) {
    void *film = ui_movie(g_ng.ui, NG_PATH);
    if (!film) return 0;
    GfxVal obj;
    gv(&obj, 0);
    ((void (*)(void *, GfxVal *, const char *))(g_base + 0xea5d40))(film, &obj, "_root.all_nut");
    if (!gv_isobj(&obj)) { gv_free(&obj); return 0; }
    int ok = 0;
    for (int i = 0; i < NG_FN_N; i++) {
        GfxVal fv;
        gv(&fv, 0);
        ((void (*)(void *, GfxVal *, void *, void *))(g_base + 0xea5d00))(film, &fv, &g_ng_handler, (void *)(intptr_t)i);
        ok += obj_set(&obj, NG_FN[i], &fv);
        gv_free(&fv);
    }
    gv_free(&obj);
    mlog("Werkzeuge: %d/%d Funktionen gesetzt (nach %d Bildern)", ok, NG_FN_N, g_ng.tries);
    return 1;
}
static void ng_free(void) {
    if (g_ng.ui) {
        ((void (*)(void *, const char *))(g_base + 0x72bb50))(g_ng.ui, NG_PATH);
        void **vt = *(void ***)g_ng.ui;
        ((void (*)(void *, int))vt[0])(g_ng.ui, 1);
        mlog("Werkzeuge: geschlossen (%d mal gespeichert)", g_ng.saves);
    }
    memset(&g_ng, 0, sizeof g_ng);
}
static int ng_open(void) {
    if (!g_mm.loader || !((int (*)(void *, const char *))(g_base + 0xc0f9a0))(g_mm.loader, NG_PATH)) {
        mlog("Werkzeuge: start_nin4.swf noch nicht geladen");
        return 0;
    }
    inv_load();
    uint8_t *ui = ((uint8_t *(*)(size_t, const char *, int))(g_base + RVA_GAME_ALLOC))(0x60, "ninjaheroes.c", __LINE__);
    if (!ui) return 0;
    memset(ui, 0, 0x60);
    ((void (*)(void *))(g_base + 0x72b060))(ui);
    void *h = NULL;
    ((void *(*)(void *, void **, const char *, int, int, int))(g_base + 0x72b870))(ui, &h, NG_PATH, 1, 4, 0);
    if (h) ((void (*)(void *))(g_base + 0xea5e70))(h);
    memset(&g_ng, 0, sizeof g_ng);
    g_ng.ui = ui; g_ng.state = 1;
    xh_in_text(XH_TITLE_NING); /* Storm 4: Kopfzeile in der Init */
    mlog("Werkzeuge: angelegt (UI %p), %d Kampf-Items im Besitz", ui, inv_count(0));
    return 1;
}
/* 1 = Ninja-Werkzeuge offen (Figur steht), 0 = zu */
static int ng_step(void) {
    if (!g_ng.state) return 0;
    if (g_ng.state == 1) {
        void *film = ui_movie(g_ng.ui, NG_PATH);
        int ready = 0;
        if (film && g_ng.tries >= 2) { /* v35-Regel: erst wenn all_ning steht, mindestens 2 Bilder */
            GfxVal c;
            gv(&c, 0);
            ((void (*)(void *, GfxVal *, const char *))(g_base + 0xea5d40))(film, &c, "_root.all_nut.all_ning");
            ready = gv_isobj(&c);
            gv_free(&c);
        }
        if (!ready || !ng_register()) {
            if (++g_ng.tries == 300) { mlog("Werkzeuge: _root.all_nut.all_ning nicht gefunden - zu"); ng_free(); return 0; }
            return 1;
        }
        GfxVal a;
        gv_bool(&a, 0); /* m_IsRightEnterKey: Storm-4-Standardbelegung */
        ((void (*)(void *, const char *, const char *, const char *, void *, void *, int))(g_base + 0x72c5d0))(
            g_ng.ui, NG_PATH, "_root.all_nut", "Initialize", NULL, &a, 1);
        /* v78 Nutzer: "Steuerkreuz-Symbole flackern (PS/Xbox-Wechsel)" - die Palette ist Storm 4 (duel_ite4), ihr
           Steuerkreuz-Bild mc_item_base aber die Connections-Klasse item_plat.nut_base (Bilder xbox/ps4/kb, kein stop).
           Connections' eigene nut_palet.Initialize ruft mc_item_base.Initialize() (Geraeteart 0x21b4bc0 ->
           CreateButtonCore, Anmeldung in der Schrift-Aktualisierung fuer spaetere Geraetewechsel); Storm 4 nie ->
           die drei Bilder liefen endlos durch. Hier wie Connections einmal aufrufen. */
        ((void (*)(void *, const char *, const char *, const char *, void *, void *, int))(g_base + 0x72c5d0))(
            g_ng.ui, NG_PATH, NG_PAD_BASE, "Initialize", NULL, NULL, 0);
        g_ng.state = 2;
        mlog("Werkzeuge: Initialize(false), Steuerkreuz-Bild nach Geraeteart");
        return 1;
    }
    if (g_ng.closed) { ng_free(); g_st.reopen = 1; return 0; } /* wie Storm 4: zurueck ins Startmenue */
    return 1;
}
/* ==== v46: Lebens-/Chakra-Anzeige oben links wie im Duell (Test v45, Entscheidung "Portraet+Leben+Chakra") ====
   Natives Connections-Duell-Flash gauge_p.gfx unveraendert (Pfad wie die EXE, FLASH_PLAT -> OTHER). EXE-Ablauf
   0x7389e0: all_nut.Initialize(is2p) -> 5 Function-Variablen auf all_nut.all_gauge_1p (Handler-Vtable 0x18f2c38, Call
   0x738130) -> all_gauge_1p.Initialize -> all_life/all_ckr/all_kwrm/all_awk/mc_team.Initialize.
   0x738130: Index 0 Gesicht 0x5987d0(seite, i, 0) -> 0x598420(tbl, figur, kostuem) (Eintrag +8), 1 Erweckung (+0x10),
   2 Name 0x598660 (+0x18), 3 Ausweich-Taste, 4 IsAwakeLeader (bool 0x1091b0); tbl = [[0x21d7490]+0x20], Eintraege
   0x28 Byte {figur, kostuem, ...}. Unser Handler liefert dieselben Tabellenwerte fuer die Hub-Figur (ohne
   Kampf-Parameter), Erweckung leer (Flash ueberspringt), Ausweich-Taste "btn_l2" (EXE-Standard), kein Leader.
   Ersatz-/Erweckungs-/Team-Anzeige aus (SetEnableKawarimiGauge/TeamGauge/AwakeGauge false). Leben voll (keine Kaempfe
   im Hub), Chakra = Sprint-Chakra. Menue: all_nut Bildmarken "out"/"in" (+ SetVisible als Sicherung). */
#define HUD_GAUGE "_root.all_nut.all_gauge_1p"
static const char *const HUD_FN[] = {"GetFaceIconName", "GetAwakeIconName", "GetNameIconName", "GetDodgeKeyName",
                                     "IsAwakeLeader"};
static const struct { uint32_t rva; uint8_t b[6]; } HUD_FUNCS[] = {
    {0x598420, {0x48, 0x89, 0x5c, 0x24, 0x08, 0x33}}, {0x598660, {0x4c, 0x8b, 0x51, 0x30, 0x48, 0xb8}},
    {0xea5d00, {0x48, 0x8b, 0x49, 0x18, 0x48, 0x8b}}, {0xea5d40, {0x48, 0x8b, 0x49, 0x18, 0x48, 0x8b}},
    {0x1091b0, {0x48, 0x89, 0x5c, 0x24, 0x08, 0x57}}, {0x1a6780, {0x48, 0x89, 0x5c, 0x24, 0x08, 0x57}},
    {0x10d7c0, {0x40, 0x53, 0x48, 0x83, 0xec, 0x30}}};
static struct { int state, tries, menu, hide_frames, logged; uint8_t *ui; float ck; } g_hud; /* state 0 aus, 1 Film, 2 laeuft, 9 Fehler */
static const char *hud_icon(int name) { /* Gesicht (0) / Name (1) der Hub-Figur aus der EXE-Tabelle */
    uint8_t *glob = NULL, *tbl = NULL;
    safe_read(g_base + 0x21d7490, &glob, 8);
    if (glob) safe_read(glob + 0x20, &tbl, 8);
    if (!tbl) return "";
    const char *(*f)(void *, int, int) = (const char *(*)(void *, int, int))(g_base + (name ? 0x598660 : 0x598420));
    const char *r = f(tbl, g_hub_chara, g_hub_costume);
    if (!r && g_hub_costume) r = f(tbl, g_hub_chara, 0); /* Kostuem ohne eigenes Bild -> Grundfigur */
    return r ? r : "";
}
static void hud_call(void *self, uint8_t *p) {
    (void)self;
    GfxVal *ret = *(GfxVal **)p, *args = *(GfxVal **)(p + 0x20);
    unsigned argc = *(uint32_t *)(p + 0x28);
    int idx = (int)*(intptr_t *)(p + 0x30), i = 0;
    if (argc >= 2 && args) i = (args[1].type & 0x8f) == 5 ? (int)args[1].v.d : (int)(int32_t)args[1].v.i;
    const char *s = NULL;
    switch (idx) {
    case 0: s = i == 0 ? hud_icon(0) : ""; break;
    case 1: s = ""; break;
    case 2: s = i == 0 ? hud_icon(1) : ""; break;
    case 3: s = "btn_l2"; break;
    default: if (ret) ((void (*)(GfxVal *, char))(g_base + 0x1091b0))(ret, 0); break;
    }
    if (s && ret) ((void (*)(GfxVal *, const char *))(g_base + 0x1a6780))(ret, s);
    if (idx >= 0 && idx < 5 && !(g_hud.logged & (1 << idx))) {
        g_hud.logged |= 1 << idx;
        mlog("Lebensanzeige: Flash ruft %s(%u Arg., i=%d) -> '%s'", HUD_FN[idx], argc, i, s ? s : "false");
    }
}
static void hud_dtor(void *self, unsigned flags) { (void)self; (void)flags; }
static void *g_hud_vt[2] = {(void *)hud_dtor, (void *)hud_call};
static struct { void **vt; volatile int32_t rc, pad; uint8_t rest[0x38]; } g_hud_handler = {g_hud_vt, 0x40000000, 0, {0}};
static void hud_inv(const char *obj, const char *fn, GfxVal *a, int n) {
    ((void (*)(void *, const char *, const char *, const char *, void *, void *, int))(g_base + 0x72c5d0))(
        g_hud.ui, HUD_PATH, obj, fn, NULL, a, n);
}
static void bh_hub_step(int show);
static void bh_hub_free(void);
static void hud_free(void) {
    bh_hub_free(); /* v68 */
    if (g_hud.ui) {
        ((void (*)(void *, const char *))(g_base + 0x72bb50))(g_hud.ui, HUD_PATH);
        void (**vt)(void *, int) = *(void (***)(void *, int))g_hud.ui;
        vt[0](g_hud.ui, 1);
        mlog("Lebensanzeige: entfernt");
    }
    memset(&g_hud, 0, sizeof g_hud);
}
static void hud_step(int menu) {
    if (!g_mm.ok || !g_mm.loader || g_hud.state == 9) return;
    GfxVal a[1];
    if (!g_hud.state) {
        if (!g_mm_nocheck)
            for (size_t i = 0; i < sizeof HUD_FUNCS / sizeof HUD_FUNCS[0]; i++)
                if (memcmp(g_base + HUD_FUNCS[i].rva, HUD_FUNCS[i].b, 6)) {
                    mlog("Lebensanzeige: EXE-Funktion %x passt nicht - Anzeige aus", HUD_FUNCS[i].rva);
                    g_hud.state = 9;
                    return;
                }
        if (!((int (*)(void *, const char *))(g_base + 0xc0f9a0))(g_mm.loader, HUD_PATH)) {
            if (++g_hud.tries == 600) mlog("Lebensanzeige: gauge_p nach 10 s noch nicht geladen");
            return;
        }
        uint8_t *ui = ((uint8_t *(*)(size_t, const char *, int))(g_base + RVA_GAME_ALLOC))(0x60, "ninjaheroes.c", __LINE__);
        if (!ui) { g_hud.state = 9; return; }
        memset(ui, 0, 0x60);
        ((void (*)(void *))(g_base + 0x72b060))(ui);
        void *h = NULL;
        ((void *(*)(void *, void **, const char *, int, int, int))(g_base + 0x72b870))(ui, &h, HUD_PATH, 1, 4, 0);
        if (h) ((void (*)(void *))(g_base + 0xea5e70))(h);
        g_hud.ui = ui; g_hud.state = 1; g_hud.tries = 0;
        mlog("Lebensanzeige: Film angelegt (UI %p, Film %p)", ui, h);
        return;
    }
    if (g_hud.state == 1) { /* warten, bis die Kinder stehen (wie Item-Liste: sonst bricht Initialize ab) */
        void *film = ui_movie(g_hud.ui, HUD_PATH);
        int ready = 0;
        ++g_hud.tries; /* auch ohne Film-Knoten zaehlen (nicht endlos warten) */
        if (film && g_hud.tries >= 2) {
            GfxVal c;
            gv(&c, 0);
            ((void (*)(void *, GfxVal *, const char *))(g_base + 0xea5d40))(film, &c, HUD_GAUGE ".all_ckr");
            ready = gv_isobj(&c);
            gv_free(&c);
        }
        if (!ready) {
            if (g_hud.tries >= 300) { mlog("Lebensanzeige: all_gauge_1p.all_ckr nicht gefunden - Anzeige aus"); hud_free(); g_hud.state = 9; }
            return;
        }
        /* v47 (Test v46: zwei Anzeigen): all_nut.Initialize(b) = "if (b == true) all_gauge_2p.visible = false"
           (ABC gauge_p.gfx) -> true = nur 1P. v46 uebergab false -> 2P-Anzeige oben rechts blieb sichtbar. */
        gv_bool(&a[0], 1); hud_inv("_root.all_nut", "Initialize", a, 1);
        GfxVal obj;
        gv(&obj, 0);
        ((void (*)(void *, GfxVal *, const char *))(g_base + 0xea5d40))(film, &obj, HUD_GAUGE);
        int ok = 0;
        for (int i = 0; i < 5 && gv_isobj(&obj); i++) {
            GfxVal fv;
            gv(&fv, 0);
            ((void (*)(void *, GfxVal *, void *, void *))(g_base + 0xea5d00))(film, &fv, &g_hud_handler, (void *)(intptr_t)i);
            ok += obj_set(&obj, HUD_FN[i], &fv);
            gv_free(&fv);
        }
        gv_free(&obj);
        hud_inv(HUD_GAUGE, "Initialize", NULL, 0);
        hud_inv(HUD_GAUGE ".all_life", "Initialize", NULL, 0);
        hud_inv(HUD_GAUGE ".all_ckr", "Initialize", NULL, 0);
        gv_bool(&a[0], 0); hud_inv(HUD_GAUGE, "SetEnableKawarimiGauge", a, 1);
        gv_bool(&a[0], 0); hud_inv(HUD_GAUGE, "SetEnableTeamGauge", a, 1);
        gv_bool(&a[0], 0); hud_inv(HUD_GAUGE, "SetEnableAwakeGauge", a, 1);
        gv_num(&a[0], 1.0); hud_inv(HUD_GAUGE ".all_life", "SetLifeRateNonDelay", a, 1);
        g_hud.ck = -1.0f; g_hud.state = 2; g_hud.menu = 0;
        GfxVal v2;
        gv(&v2, 0);
        ((void (*)(void *, GfxVal *, const char *))(g_base + 0xea5d40))(film, &v2, "_root.all_nut.all_gauge_2p.visible");
        int vis2 = (v2.type & 0x8f) == 2 ? (int)(v2.v.i & 0xff) : -1; /* 1 sichtbar, 0 aus, -1 nicht lesbar */
        gv_free(&v2);
        mlog("Lebensanzeige: bereit nach %d Bildern, %d/5 Funktionen gesetzt, Figur %d Kostuem %d: Gesicht '%s', Name '%s', "
             "2P-Anzeige sichtbar=%d (soll 0)", g_hud.tries, ok, g_hub_chara, g_hub_costume, hud_icon(0), hud_icon(1), vis2);
    }
    if (menu != g_hud.menu) { /* Menue auf -> "out" (und danach unsichtbar), zu -> sichtbar + "in" */
        if (!menu) { gv_bool(&a[0], 1); hud_inv("_root.all_nut", "SetVisible", a, 1); }
        gv_str(&a[0], menu ? "out" : "in"); hud_inv("_root.all_nut", "gotoAndPlay", a, 1);
        g_hud.menu = menu; g_hud.hide_frames = menu ? 30 : 0;
    }
    if (g_hud.hide_frames && !--g_hud.hide_frames) { gv_bool(&a[0], 0); hud_inv("_root.all_nut", "SetVisible", a, 1); }
    /* v68 Nutzer: Spielername statt Figurenname (Namensbild dmy_name aus, Name aus nh_gaugenet darueber) */
    {
        GfxVal z;
        gv_num(&z, 0.0);
        ((void (*)(void *, const char *, const char *, const char *, void *))(g_base + RVA_UI_SET))(g_hud.ui, HUD_PATH,
            HUD_GAUGE ".dmy_name", "alpha", &z);
        bh_hub_step(!menu);
    }
    float ck = g_fl.chakra, d = ck - g_hud.ck;
    if (d > 0.002f || d < -0.002f || (ck >= 1.0f && g_hud.ck < 1.0f) || (ck <= 0.0f && g_hud.ck > 0.0f)) {
        gv_num(&a[0], ck); hud_inv(HUD_GAUGE ".all_ckr", "SetChakraRateNonDelay", a, 1);
        g_hud.ck = ck;
    }
}
/* v32-Test: Hub endete ueber nh_bms_onenter (0x14a schliesst sich bei End selbst), nicht ueber Zustand End
   -> mm_free lief nie, Minimap blieb im Hauptmenue stehen (und beim naechsten Hub-Start wurde keine neue angelegt). */
static void nh_fx_free(void);
/* ==== v48: Hintergrundmusik in Konoha (Test v47 "Ich moechte in Konoha die BGM", Entscheidung adv00) ====
   Storm-4-Abenteuermusik adv00 ist als neues Stueck BGM_adv00 = Cue 217 in Connections BGM.acb eingebettet
   (tools/bgm_hub.py -> data/sound/Bgm/BGM.xfbin in launch/sound.cpk). Abspielen wie das Ereignis 0x13 hinter
   ccAdvPlayStageBgm (0x8fd742): Verwalter [0x21c8ca0], laeuft ein anderes Stueck -> Stopp 0x936690(verwalter, platz 0),
   dann 0x933e00(verwalter, cue, platz 0, ueberblenden -1 = Standard, liste 0 = BGM.acb). Beim Verlassen nur Stopp:
   das Hauptmenue waehlt seine Musik selbst (Einstellung, auch DLC-Liste) wie nach der Figurenauswahl. */
#define RVA_BGM_MGR_PTR 0x21c8ca0
#define RVA_BGM_PLAY    0x933e00
#define RVA_BGM_STOP    0x936690
#define RVA_BGM_EV13    0x8fd742 /* mov rcx,[rip+..] -> Verwalter (Pruefung der Adresse) */
#define NH_BGM_CUE      217
#define NH_BGM_NINJAS   218 /* v73: mp3 des Nutzers (BGM_nhninjas) solange das Menue "Ninjas" offen ist */
#define NH_BGM_PROFIL   219 /* v82: Track 79.mp3 des Nutzers (BGM_nhprofil) solange das Online Profil offen ist */
#define NH_BGM_SUCHE    220 /* v83: Track 03.mp3 des Nutzers (BGM_nhsuche) solange die Siegerpose im Hub laeuft */
static struct { int on, checked, ok, ninjas; } g_bgm;
static int bgm_ok(void) {
    static const uint8_t play[] = {0x48, 0x89, 0x5c, 0x24, 0x10, 0x57}, stop[] = {0x48, 0x89, 0x5c, 0x24, 0x08, 0x57},
                         ev[] = {0x48, 0x8b, 0x0d, 0x57, 0xb5, 0x8c, 0x01};
    if (!g_bgm.checked) {
        g_bgm.checked = 1;
        g_bgm.ok = g_mm_nocheck || (!memcmp(g_base + RVA_BGM_PLAY, play, 6) && !memcmp(g_base + RVA_BGM_STOP, stop, 6) &&
                                    !memcmp(g_base + RVA_BGM_EV13, ev, 7));
        if (!g_bgm.ok) mlog("Musik: EXE-Funktionen passen nicht - ohne Musik");
    }
    return g_bgm.ok;
}
static void bgm_play(void) {
    if (!bgm_ok()) return;
    uint8_t *m = *(uint8_t **)(g_base + RVA_BGM_MGR_PTR);
    if (!m) { if (!g_bgm.on) mlog("Musik: kein Musik-Verwalter"); return; }
    int32_t before = *(int32_t *)(m + 0x84), off = *(int32_t *)(m + 0x30);
    if (g_bgm.on && g_bgm.ninjas) return; /* v73 */
    if (g_bgm.on && before == NH_BGM_CUE) { mlog("Musik: BGM_adv00 laeuft weiter (Gebietswechsel)"); return; } /* v49 */
    if (g_bgm.on) mlog("Musik: BGM_adv00 lief nicht mehr (jetzt Cue %d) - neu gestartet", before);
    if (before != NH_BGM_CUE) ((void (*)(void *, int))(g_base + RVA_BGM_STOP))(m, 0);
    ((void (*)(void *, int, int, float, int))(g_base + RVA_BGM_PLAY))(m, NH_BGM_CUE, 0, -1.0f, 0);
    g_bgm.on = 1;
    mlog("Musik: BGM_adv00 (Cue %d) gestartet - vorher Cue %d, jetzt %d%s", NH_BGM_CUE, before, *(int32_t *)(m + 0x84),
         off ? " (Verwalter gesperrt +0x30)" : "");
}
static void bgm_stop(void) {
    if (!g_bgm.on) return;
    g_bgm.on = 0;
    uint8_t *m = *(uint8_t **)(g_base + RVA_BGM_MGR_PTR);
    g_bgm.ninjas = 0;
    if (m && (*(int32_t *)(m + 0x84) == NH_BGM_CUE || *(int32_t *)(m + 0x84) == NH_BGM_NINJAS ||
              *(int32_t *)(m + 0x84) == NH_BGM_PROFIL || *(int32_t *)(m + 0x84) == NH_BGM_SUCHE)) {
        ((void (*)(void *, int))(g_base + RVA_BGM_STOP))(m, 0);
        mlog("Musik: Hub-Musik gestoppt");
    }
}
/* v73: Menue "Ninjas" auf -> BGM_nhninjas, zu -> wieder BGM_adv00 (nur solange die Hub-Musik laeuft) */
static void bgm_ninjas(int on) {
    if (!g_bgm.on || !bgm_ok() || g_bgm.ninjas == on) return;
    uint8_t *m = *(uint8_t **)(g_base + RVA_BGM_MGR_PTR);
    if (!m) return;
    int cue = on ? NH_BGM_NINJAS : NH_BGM_CUE;
    g_bgm.ninjas = on;
    ((void (*)(void *, int))(g_base + RVA_BGM_STOP))(m, 0);
    ((void (*)(void *, int, int, float, int))(g_base + RVA_BGM_PLAY))(m, cue, 0, -1.0f, 0);
    mlog("Musik: Ninjas-Menue %s -> Cue %d (jetzt %d)", on ? "auf" : "zu", cue, *(int32_t *)(m + 0x84));
}
/* v82 (Nutzer: "sobald Online Profil offen ist Track abspielen", Schleife, danach Hub-Musik): Karte offen -> Cue 219.
   Die Hub-Musik ist da schon aus (op_go -> bgm_stop); zurueck im Hub startet bgm_play wieder BGM_adv00 (stoppt vorher). */
static void bgm_profil(const char *why) {
    if (!bgm_ok()) return;
    uint8_t *m = *(uint8_t **)(g_base + RVA_BGM_MGR_PTR);
    if (!m) { mlog("Musik: kein Musik-Verwalter (Online Profil)"); return; }
    int32_t before = *(int32_t *)(m + 0x84);
    if (before == NH_BGM_PROFIL) return;
    ((void (*)(void *, int))(g_base + RVA_BGM_STOP))(m, 0);
    ((void (*)(void *, int, int, float, int))(g_base + RVA_BGM_PLAY))(m, NH_BGM_PROFIL, 0, -1.0f, 0);
    mlog("Musik: Online Profil %s -> BGM_nhprofil (Cue %d, vorher %d, jetzt %d)", why, NH_BGM_PROFIL, before,
         *(int32_t *)(m + 0x84));
}
/* v83: Pose an -> Cue 220 (Schleife), Pose aus -> wieder BGM_adv00 (nur solange die Hub-Musik laeuft) */
static void bgm_suche(int on) {
    if (!g_bgm.on || !bgm_ok()) return;
    uint8_t *m = *(uint8_t **)(g_base + RVA_BGM_MGR_PTR);
    if (!m) return;
    int32_t before = *(int32_t *)(m + 0x84);
    int cue = on ? NH_BGM_SUCHE : NH_BGM_CUE;
    if (before == cue) return;
    if (!on && before != NH_BGM_SUCHE) return; /* laeuft schon etwas anderes */
    ((void (*)(void *, int))(g_base + RVA_BGM_STOP))(m, 0);
    ((void (*)(void *, int, int, float, int))(g_base + RVA_BGM_PLAY))(m, cue, 0, -1.0f, 0);
    if (g_pose.logged < 40) mlog("Musik: Siegerpose %s -> Cue %d (vorher %d, jetzt %d)", on ? "an" : "aus", cue, before,
                                 *(int32_t *)(m + 0x84));
}
static void sh_free(void); /* v51: Laden (weiter unten) */
/* ==== v53: Symbol-Lader im Hub (Nutzerwunsch "Direkt danach", NOTIZEN "v53") ====
   Flash-ExtendLoader (Item-Liste, Ninja-Werkzeuge, Kaufliste) ruft per ExternalInterface ScriptLoadXfbin 0x780720 /
   ScriptUnloadXfbin 0x780950 / ScriptIsLoadedXfbin 0x780500. Das eigentliche Laden/Entladen laeuft ueber den globalen
   Ressourcenverwalter [[0x21be8c0]+8] (0x10b2d30 Laden mit Zaehler, 0x10b3100 Entladen, 0x10b2a20 geladen?); nur die
   Buchfuehrung danach (0x7998f0 / 0x79c1b0: Pfad je Film in [0x21d7608]+0x2f8 merken) braucht den Hauptmenue-Verwalter
   [0x21d7608] - der fehlt im Hub (Absturz 0x79959e, Test v39). v40-v52 haben deshalb beide Handler ganz uebersprungen
   -> nichts geladen, keine Symbole. v53 ersetzt nur die beiden Buchfuehrungs-Aufrufe (je 12 Byte
   "mov rcx,[0x21d7608]; call ..." -> "mov rax,fn; call rax"): mit Verwalter laeuft das Original, ohne fuehrt die DLL
   eine eigene Liste (Pfad + Anzahl) und raeumt das 0x38-Byte-Pfadobjekt wie das Original-Ende auf. Was beim
   Hub-Ende noch geladen ist, entlaedt nh_hub_ui_free wie ScriptUnloadXfbin (0x10b3100 mit derselben Kennung).
   Laden (0x780868, 16 Byte "mov rcx,[0x21be8c0]; mov rcx,[rcx+8]; call 0x10b2d30") geht ueber nh_xf_load: im Hub
   werden Platzhalter-Dateien (Storm-4-start_ning fordert fuer leere Zeilen "../duel_item/null.xfbin" an) nicht
   angefordert - ScriptIsLoadedXfbin meldet dann "geladen" (nicht in der Liste), wie bisher fuer alle Symbole. */
#define RVA_XFBIN_OWNER      0x21d7608 /* Hauptmenue-Verwalter (im Hub null) */
#define RVA_XF_RESMGR        0x21be8c0 /* globaler Ressourcenverwalter, +8 Datei-Liste */
#define RVA_XF_SCENEMGR      0x2335cd8 /* Szenen-Verwalter (ScriptUnloadXfbin: Kennung 0x175/0x73/0x1af aktiv?) */
#define RVA_XF_LOAD_SITE     0x780868
#define RVA_XF_REG_SITE      0x78088b
#define RVA_XF_UNREG_SITE    0x780af7
#define RVA_XF_LOAD          0x10b2d30
#define RVA_XF_UNLOAD        0x10b3100
#define RVA_XF_REG           0x7998f0
#define RVA_XF_UNREG         0x79c1b0
#define RVA_XF_SCENE_ON      0x109e300
#define RVA_XF_PATHOBJ_VT    0x1761388 /* Grund-vtable, die das Original beim Aufraeumen eintraegt */
#define XF_MAX 64
#define XF_LOG_MAX 40
static const uint8_t ORIG_XF_LOAD_SITE[16] = {0x48, 0x8b, 0x0d, 0x51, 0xe0, 0xa3, 0x01, 0x48, 0x8b, 0x49, 0x08,
                                              0xe8, 0xb8, 0x24, 0x93, 0x00};
static const uint8_t ORIG_XF_REG_SITE[12] = {0x48, 0x8b, 0x0d, 0x76, 0x6d, 0xa5, 0x01, 0xe8, 0x59, 0x90, 0x01, 0x00};
static const uint8_t ORIG_XF_UNREG_SITE[12] = {0x48, 0x8b, 0x0d, 0x0a, 0x6b, 0xa5, 0x01, 0xe8, 0xad, 0xb6, 0x01, 0x00};
static struct { char path[160]; int n; } g_xf[XF_MAX];
static int g_xf_logs, g_xf_on;
static int xf_dummy(const char *path) { /* Flash haengt null/undefined an: "../duel_item/" + null + ".xfbin" */
    const char *b = strrchr(path, '/');
    b = b ? b + 1 : path;
    return !strcmp(b, "null.xfbin") || !strcmp(b, "undefined.xfbin") || !strcmp(b, ".xfbin");
}
static const char *xf_str(const uint8_t *o) { /* std::string im Pfadobjekt: +0x18 Text/Zeiger, +0x28 Laenge, +0x30 Platz */
    return *(const uint64_t *)(o + 0x30) >= 0x10 ? *(const char *const *)(o + 0x18) : (const char *)(o + 0x18);
}
static void xf_destroy(uint8_t *o) { /* wie das Ende von 0x7998f0 / 0x79c1b0 */
    if (*(uint64_t *)(o + 0x30) >= 0x10) {
        void *buf = *(void **)(o + 0x18);
        int id = ((int (*)(void *))(g_base + 0x1273770))(o);
        ((void (*)(int))(g_base + 0x1273960))(id);
        ((void (*)(void *))(g_base + 0x12732b0))(buf);
        ((void (*)(void))(g_base + 0x1273900))();
    }
    *(uint64_t *)(o + 0x28) = 0;
    *(uint64_t *)(o + 0x30) = 0xf;
    o[0x18] = 0;
    *(void **)o = g_base + RVA_XF_PATHOBJ_VT;
}
static void xf_note(const char *path, int d) {
    int free_i = -1;
    for (int i = 0; i < XF_MAX; i++) {
        if (g_xf[i].n > 0 && !strcmp(g_xf[i].path, path)) {
            g_xf[i].n += d;
            if (g_xf[i].n <= 0) { g_xf[i].n = 0; g_xf[i].path[0] = 0; }
            return;
        }
        if (free_i < 0 && g_xf[i].n == 0) free_i = i;
    }
    if (d <= 0) return; /* nie gemerkt (z. B. close() + unload() nacheinander) */
    if (free_i < 0 || strlen(path) >= sizeof g_xf[0].path) { mlog("Symbole: Liste voll/Pfad zu lang - %s", path); return; }
    snprintf(g_xf[free_i].path, sizeof g_xf[free_i].path, "%s", path);
    g_xf[free_i].n = d;
}
/* ScriptLoadXfbin 0x780868: rcx (Verwalter) holt sich die Funktion selbst; rdx Pfad, r8d 2, r9d 1 */
static void nh_xf_load(void *unused, const char *path, int a, int b) {
    (void)unused;
    uint8_t *rm = *(uint8_t **)(g_base + RVA_XF_RESMGR);
    if (!rm || !path) return;
    if (!*(void **)(g_base + RVA_XFBIN_OWNER)) { /* nur im Hub (ohne Hauptmenue-Verwalter) */
        if (xf_dummy(path)) return;
        if (g_xf_logs < XF_LOG_MAX) { g_xf_logs++; mlog("Symbole: lade %s", path); }
    }
    ((void (*)(void *, const char *, int, int))(g_base + RVA_XF_LOAD))(*(void **)(rm + 8), path, a, b);
}
/* 0x78088b / 0x780af7: rcx frei, rdx Film (Schluessel), r8 Pfadobjekt-Kopie (wird hier aufgeraeumt) */
static void nh_xf_reg(void *unused, void *film, uint8_t *po) {
    (void)unused;
    void *owner = *(void **)(g_base + RVA_XFBIN_OWNER);
    if (owner) { ((void (*)(void *, void *, void *))(g_base + RVA_XF_REG))(owner, film, po); return; }
    const char *s = xf_str(po);
    if (!xf_dummy(s)) xf_note(s, 1);
    xf_destroy(po);
}
static void nh_xf_unreg(void *unused, void *film, uint8_t *po) {
    (void)unused;
    void *owner = *(void **)(g_base + RVA_XFBIN_OWNER);
    if (owner) { ((void (*)(void *, void *, void *))(g_base + RVA_XF_UNREG))(owner, film, po); return; }
    xf_note(xf_str(po), -1);
    xf_destroy(po);
}
static int xf_flag(void) { /* wie ScriptUnloadXfbin 0x780a80: 1 nur, wenn keine der Szenen 0x175/0x73/0x1af laeuft */
    void *sm = *(void **)(g_base + RVA_XF_SCENEMGR);
    if (!sm) return 0;
    int (*on)(void *, int) = (int (*)(void *, int))(g_base + RVA_XF_SCENE_ON);
    return !on(sm, 0x175) && !on(sm, 0x73) && !on(sm, 0x1af);
}
static void xf_unload_all(void) { /* Hub-Ende: was die Filme nicht selbst entladen haben */
    uint8_t *rm = *(uint8_t **)(g_base + RVA_XF_RESMGR);
    int files = 0, refs = 0;
    for (int i = 0; i < XF_MAX; i++) {
        if (g_xf[i].n <= 0) continue;
        files++;
        if (rm && !*(void **)(g_base + RVA_XFBIN_OWNER)) {
            int fl = xf_flag();
            for (int k = 0; k < g_xf[i].n; k++, refs++)
                ((void (*)(void *, const char *, int))(g_base + RVA_XF_UNLOAD))(*(void **)(rm + 8), g_xf[i].path, fl);
        }
    }
    if (files) mlog("Symbole: Hub-Ende - %d Dateien (%d Verweise) entladen", files, refs);
    memset(g_xf, 0, sizeof g_xf);
    g_xf_logs = 0;
}
/* 0x780720/0x780950-Vorschalthaken (statt v40-Verwalter-Pruefung): nur noch ohne Ressourcen-/Szenen-Verwalter
   ueberspringen (kommt nicht vor, reine Absicherung) */
static int nh_xfbin_load_guard(void) {
    if (*(void **)(g_base + RVA_XF_RESMGR)) return 0;
    static int logged;
    if (!logged++) mlog("Symbole: ScriptLoadXfbin ohne Ressourcenverwalter - uebersprungen");
    return 1;
}
static int nh_xfbin_unload_guard(void) {
    if (*(void **)(g_base + RVA_XF_RESMGR) && *(void **)(g_base + RVA_XF_SCENEMGR)) return 0;
    static int logged;
    if (!logged++) mlog("Symbole: ScriptUnloadXfbin ohne Ressourcen-/Szenen-Verwalter - uebersprungen");
    return 1;
}
static void xf_put_call(uint8_t *site, size_t len, void *fn) { /* (len-12) nop + mov rax,fn + call rax */
    uint8_t b[16];
    size_t n = len - 12;
    memset(b, 0x90, n);
    b[n] = 0x48; b[n + 1] = 0xb8; memcpy(b + n + 2, &fn, 8); b[n + 10] = 0xff; b[n + 11] = 0xd0;
    write_code(site, b, len);
}
/* v72h: Flash-Rueckmeldung RemoveFromUpdateFontList (0x77ffb0, Registrierung 0x588ec) ruft bei 0x780019
   "mov rcx,[0x21d7608]; call 0x79c030" ohne Pruefung - im Hub fehlt der Hauptmenue-Verwalter (Absturz exe+79c061 nach
   der Team-Formation beim Oeffnen des Startmenues, Test v72b/v72g). Ohne Verwalter: wie der "nicht gefunden"-Weg von
   0x79c030 (0x79c13e): Text-Objekt (rdx) aufraeumen, Film-Verweis (*r8) freigeben (0xea5e70). */
#define RVA_FONT_RM_SITE 0x780019
static const uint8_t ORIG_FONT_RM_SITE[12] = {0x48, 0x8b, 0x0d, 0xe8, 0x75, 0xa5, 0x01, 0xe8, 0x0b, 0xc0, 0x01, 0x00};
static void nh_font_rm(void *unused, uint8_t *str, void **film) {
    (void)unused;
    void *owner = *(void **)(g_base + RVA_XFBIN_OWNER);
    if (owner) { ((void (*)(void *, void *, void *))(g_base + 0x79c030))(owner, str, film); return; }
    static int logged;
    if (logged++ < 3) mlog("Schrift: RemoveFromUpdateFontList ohne Hauptmenue-Verwalter - uebersprungen");
    if (str) xf_destroy(str);
    if (film && *film) ((void (*)(void *))(g_base + 0xea5e70))(*film);
}
static void patch_font_rm(void) {
    uint8_t *site = g_base + RVA_FONT_RM_SITE;
    if (memcmp(site, ORIG_FONT_RM_SITE, sizeof ORIG_FONT_RM_SITE)) { mlog("FEHLER: RemoveFromUpdateFontList-Stelle passt nicht"); return; }
    xf_put_call(site, sizeof ORIG_FONT_RM_SITE, (void *)nh_font_rm);
    mlog("RemoveFromUpdateFontList im Hub abgesichert");
}
static int patch_xfbin_hub(void) {
    uint8_t *ld = g_base + RVA_XF_LOAD_SITE, *rg = g_base + RVA_XF_REG_SITE, *ur = g_base + RVA_XF_UNREG_SITE;
    if (memcmp(ld, ORIG_XF_LOAD_SITE, sizeof ORIG_XF_LOAD_SITE) || memcmp(rg, ORIG_XF_REG_SITE, sizeof ORIG_XF_REG_SITE) ||
        memcmp(ur, ORIG_XF_UNREG_SITE, sizeof ORIG_XF_UNREG_SITE)) {
        mlog("FEHLER: Symbol-Lader-Stellen passen nicht zur EXE-Version - Symbole im Hub bleiben aus");
        return 0;
    }
    xf_put_call(ld, sizeof ORIG_XF_LOAD_SITE, (void *)nh_xf_load);
    xf_put_call(rg, sizeof ORIG_XF_REG_SITE, (void *)nh_xf_reg);
    xf_put_call(ur, sizeof ORIG_XF_UNREG_SITE, (void *)nh_xf_unreg);
    g_xf_on = 1;
    mlog("Symbol-Lader im Hub gepatcht (Laden 0x780868, Buchfuehrung 0x78088b/0x780af7)");
    return 1;
}
static void nh_hub_ui_free(void) {
    bgm_stop();
    nb_free_ui(); /* v54 */
    sh_free();
    st_close();
    it_free();
    ng_free(); /* v52 */
    nh_fx_free();
    hud_free();
    np_free(); /* v58 */
    mm_free();
    xf_unload_all(); /* v53: nach den Filmen */
}
/* ==== v44: Kopfzeile "Hauptmenue" + Ryo wie Storm 4 ====
   Storm 4 (ccUiFlashAdvStartTop::Init, in Connections noch vorhanden 0x7331ed): holt die Eigenschaft "xcmn_header"
   (Kopfzeilen-Objekt) und ruft Initialize(1) 0x760850, SetTitle(4) 0x75f9a0, SetMoney(Ryo, 0) 0x760290, InAnm 0x75f0a0;
   Schliessen -> OutAnm 0x75f5c0. Im Hub gibt es das Objekt nicht -> die DLL legt es wie das 0x3-Freier-Kampf-Menue an
   (0x877105): 0x98 Byte, Ctor 0x75ec50, Film laden 0x75f1c0(kopf, 5) (xcmn_header.swf, vorher ueber den Minimap-Lader
   angefordert). Titel 4 = ../msg_head/LANG/head_start.xfbin = natives Connections-Schriftbild "Hauptmenue" (auch Storm 4
   nutzt Titel 4). Ryo = Ninja-Heroes-Ryo (Speicherdatei). Freigabe 0x75efd0 + Vtable[0](kopf, 1).
   Unschaerfe: Storm 4 SetAdvBlur (0x4e2554, Werte aus dem Abenteuer 0x48da60: Typ 0, 50, 50, 20, 0.8, -, 0.0, 0, 50
   Bilder). Connections hat denselben Regler als ccSetBlur-Kern 0x5c2740(Typ, f1, f2, f3, f5, f6, Bilder0, Bilder) im
   Stand-Demo-Verwalter (0x610040()+0xf0) = unser Hub (ein Storm-4-Wert entfaellt dort). Aus: ccInitBlur-Kern 0x5c1310
   (Typ 0, alles 0 = sofort aus, wie Storm 4 InitAdvBlur). */
#define RVA_XH_CTOR    0x75ec50
#define RVA_XH_LOAD    0x75f1c0
#define RVA_XH_INIT    0x760850
#define RVA_XH_TITLE   0x75f9a0
#define RVA_XH_MONEY   0x760290
#define RVA_XH_IN      0x75f0a0
#define RVA_XH_OUT     0x75f5c0
#define RVA_XH_RELEASE 0x75efd0
#define RVA_XH_BP      0x75f5f0 /* v68: SetBP(kopf, KP, nur_merken) - Kopfzeile Titel 4 zeigt KP (sonst 99999999) */
#define RVA_XH_RANK    0x760460 /* v68: SetRank(kopf, Rang 1..40, nur_merken) - Schild neben den KP */
/* v52: Text-Titel wie Storm 4 0x652c14 (dort SetTitle(hdr, 28) in der Ninja-Werkzeuge-Steuerung 0x633d78): Tabelle
   [rbp + i*8 - 0x10] Nachrichtenschluessel -> 0x109b200 (= Haken 0x10b7460) -> Flash SetHeader(String). Connections
   hat einen Eintrag mehr (10 Network_text_0750) -> item_list_003 "Ninja-Werkzeuge bearbeiten" = 29. SetHeader schreibt
   nur in die kleine Kopfzeile (Initialize(0), wie Storm 4 0x653334(hdr, 0)). */
#define RVA_XH_TITLE_TXT 0x75fa80 /* Titel-Nummer XH_TITLE_NING steht beim Werkzeuge-Teil */
#define RVA_BLUR_SET   0x5c2740
#define RVA_BLUR_INIT  0x5c1310
/* v48: Abtastart wie die Connections-Hub-Szenen (ccSetBlurSamplingType-Kern, schreibt Verwalter +0xcc/+0x84) */
#define RVA_BLUR_SAMP  0x5c28e0
#define RVA_FX_ON      0x610060 /* Effekte erlaubt? (wie im Blur-Kern) */
#define RVA_FX_MGR     0x610040 /* Szenen-Verwalter, +0xf0 = Stand-Demo-Verwalter */
#define XH_TITLE_MAIN  4
static const struct { uint32_t rva; uint8_t b[6]; } FX_FUNCS[] = {
    {RVA_XH_CTOR, {0x40, 0x53, 0x48, 0x83, 0xec, 0x20}}, {RVA_XH_LOAD, {0x48, 0x89, 0x5c, 0x24, 0x18, 0x57}},
    {RVA_XH_INIT, {0x48, 0x89, 0x5c, 0x24, 0x08, 0x48}}, {RVA_XH_TITLE, {0x48, 0x89, 0x5c, 0x24, 0x08, 0x48}},
    {RVA_XH_MONEY, {0x48, 0x89, 0x5c, 0x24, 0x08, 0x48}}, {RVA_XH_IN, {0x48, 0x8b, 0x81, 0x90, 0x00, 0x00}},
    {RVA_XH_OUT, {0x48, 0x8b, 0x81, 0x90, 0x00, 0x00}}, {RVA_XH_RELEASE, {0x40, 0x53, 0x48, 0x83, 0xec, 0x20}},
    {RVA_XH_TITLE_TXT, {0x48, 0x89, 0x5c, 0x24, 0x18, 0x55}},
    {RVA_XH_BP, {0x48, 0x89, 0x5c, 0x24, 0x08, 0x48}}, {RVA_XH_RANK, {0x48, 0x89, 0x5c, 0x24, 0x08, 0x48}},
    {RVA_BLUR_SET, {0x40, 0x53, 0x48, 0x83, 0xec, 0x50}}, {RVA_BLUR_INIT, {0x40, 0x57, 0x48, 0x83, 0xec, 0x50}},
    {RVA_BLUR_SAMP, {0x48, 0x83, 0xec, 0x38, 0x0f, 0x29}}, {RVA_FX_ON, {0x48, 0x8b, 0x05, 0x79, 0x74, 0xd2}},
    {RVA_FX_MGR, {0x48, 0x8b, 0x05, 0x49, 0x74, 0xbc}}};
static struct { int checked, ok, blur, shown, tries, samp_saved; float samp_old; uint8_t *hdr; } g_fx;
static int fx_ok(void) {
    if (!g_fx.checked) {
        g_fx.checked = 1; g_fx.ok = 1;
        if (!g_mm_nocheck)
            for (size_t i = 0; i < sizeof FX_FUNCS / sizeof FX_FUNCS[0]; i++)
                if (memcmp(g_base + FX_FUNCS[i].rva, FX_FUNCS[i].b, 6)) {
                    g_fx.ok = 0;
                    mlog("Kopfzeile/Unschaerfe: EXE-Funktion %x passt nicht - aus", FX_FUNCS[i].rva);
                }
    }
    return g_fx.ok;
}
static void xh_create(void) { /* sobald xcmn_header.swf geladen ist (einmal je Hub-Besuch) */
    if (g_fx.hdr || !fx_ok() || !g_mm.loader || g_fx.tries > 600) return;
    if (!((int (*)(void *, const char *))(g_base + 0xc0f9a0))(g_mm.loader, XH_PATH)) {
        if (++g_fx.tries == 600) mlog("Kopfzeile: xcmn_header.swf nach 10 s nicht geladen - ohne Kopfzeile");
        return;
    }
    uint8_t *h = ((uint8_t *(*)(size_t, const char *, int))(g_base + RVA_GAME_ALLOC))(0x98, "ninjaheroes.c", __LINE__);
    if (!h) return;
    memset(h, 0, 0x98);
    ((void (*)(void *))(g_base + RVA_XH_CTOR))(h);
    ((void (*)(void *, int))(g_base + RVA_XH_LOAD))(h, 5);
    g_fx.hdr = h;
    g_fx.shown = 0;
    mlog("Kopfzeile: xcmn_header angelegt (%p)", h);
}
/* v51: Titel 6 = ../msg_head/LANG/head_bndi.xfbin (Bandai-Warenhaus), 4 = Hauptmenue */
static void xh_in_title(int title) { /* wie Storm-4-Startmenue Init: Titel + Ryo einblenden */
    if (!g_fx.hdr) return;
    inv_load(); /* Ryo aus der Ninja-Heroes-Speicherdatei (sonst erst beim Oeffnen der Item-Liste geladen) */
    ((void (*)(void *, int))(g_base + RVA_XH_INIT))(g_fx.hdr, 1);
    ((void (*)(void *, int))(g_base + RVA_XH_TITLE))(g_fx.hdr, title);
    ((void (*)(void *, int, int))(g_base + RVA_XH_MONEY))(g_fx.hdr, g_ryo, 0);
    ((void (*)(void *))(g_base + RVA_XH_IN))(g_fx.hdr);
    /* v68 Nutzer: KP wie Online - eigener Stand (Start 0), Rang-Schild passend zu den KP */
    ((void (*)(void *, int, int))(g_base + RVA_XH_BP))(g_fx.hdr, g_kp, 0);
    ((void (*)(void *, int, int))(g_base + RVA_XH_RANK))(g_fx.hdr, nb_rank_of_kp(g_kp), 0);
    if (!g_fx.shown) mlog("Kopfzeile: Titel %d eingeblendet (Ryo %d, KP %d, Rang %d)", title, g_ryo, g_kp, nb_rank_of_kp(g_kp));
    g_fx.shown = 1;
}
static void xh_in(void) { xh_in_title(XH_TITLE_MAIN); }
static void xh_in_text(int title) { /* v52: wie Storm-4-Ninja-Werkzeuge Init - kleine Kopfzeile, Text-Titel, ohne Ryo */
    if (!g_fx.hdr) return;
    ((void (*)(void *, int))(g_base + RVA_XH_INIT))(g_fx.hdr, 0);
    ((void (*)(void *, int))(g_base + RVA_XH_TITLE_TXT))(g_fx.hdr, title);
    ((void (*)(void *))(g_base + RVA_XH_IN))(g_fx.hdr);
    mlog("Kopfzeile: Text-Titel %d eingeblendet", title);
    g_fx.shown = 1;
}
static void xh_money(void) { /* v51: Ryo nach dem Kauf */
    if (g_fx.hdr && g_fx.shown) ((void (*)(void *, int, int))(g_base + RVA_XH_MONEY))(g_fx.hdr, g_ryo, 0);
}
static void xh_out(void) {
    if (!g_fx.hdr || !g_fx.shown) return;
    ((void (*)(void *))(g_base + RVA_XH_OUT))(g_fx.hdr);
    g_fx.shown = 0;
}
static float *blur_samp_ptr(void) { /* wie der Blur-Kern: nur wenn Effekte an und Stand-Demo-Verwalter da */
    if (!((int (*)(void))(g_base + RVA_FX_ON))()) return NULL;
    uint8_t *m = ((uint8_t *(*)(void))(g_base + RVA_FX_MGR))();
    uint8_t *d = m ? *(uint8_t **)(m + 0xf0) : NULL;
    return d ? (float *)(d + 0xcc) : NULL;
}
static void blur_set(int on) {
    if (g_fx.blur == on || !fx_ok()) return;
    if (on) {
        /* v48: wie die Connections-Hub-Szenen (ads_s010_sta_020 u. a.): ccSetBlurSamplingType(2.0), dann
           ccSetBlur(0, 50, 50, 20, 0.8, 1.0, 0, n) - vorher 0.0 statt 1.0 und ohne Abtastart (sah komisch aus) */
        float *sp = blur_samp_ptr();
        g_fx.samp_saved = sp != NULL;
        g_fx.samp_old = sp ? *sp : 0.0f;
        ((void (*)(float))(g_base + RVA_BLUR_SAMP))(2.0f);
        /* v68 Nutzer: "wie Storm 4 Abenteuer" - S4 SetAdvBlur 0x4e2554 im Abenteuer 0x48da60 (0, 50, 50, 20, 0.8, 2.0, 0.0,
           0, 50): +0xd0 0.8, +0xcc 2.0 (= Abtastart oben), +0xc8 0.0, +0xb0 0, +0xb4 50. v48 hatte +0xc8 1.0 und 20 Bilder. */
        ((void (*)(int, float, float, float, float, float, int, int))(g_base + RVA_BLUR_SET))(0, 50.0f, 50.0f, 20.0f,
                                                                                           0.8f, 0.0f, 0, 50);
    } else {
        ((void (*)(int, float, float, float, float, float))(g_base + RVA_BLUR_INIT))(0, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f);
        if (g_fx.samp_saved) ((void (*)(float))(g_base + RVA_BLUR_SAMP))(g_fx.samp_old); /* Abtastart zurueck */
        g_fx.samp_saved = 0;
    }
    g_fx.blur = on;
    if (on) mlog("Unschaerfe hinter dem Menue: an (Abtastart 2.0, vorher %.1f)", g_fx.samp_saved ? g_fx.samp_old : -1.0f);
    else mlog("Unschaerfe hinter dem Menue: aus");
}
/* jedes Hub-Bild nach st_step: open = Startmenue oder Item-Liste offen */
static void nh_menu_fx(int open) {
    xh_create();
    /* v73: keine Unschaerfe mehr (Nutzer: Eingabe stockte); Abdunkeln steckt jetzt in den Menue-Filmen (tools/gfx_dim.py) */
    if (open) return;
    blur_set(0);
    xh_out();
}
static void nh_fx_free(void) { /* Hub-Ende */
    blur_set(0);
    if (g_fx.hdr) {
        ((void (*)(void *))(g_base + RVA_XH_RELEASE))(g_fx.hdr);
        void (**vt)(void *, int) = *(void (***)(void *, int))g_fx.hdr;
        vt[0](g_fx.hdr, 1);
        mlog("Kopfzeile: entfernt");
    }
    g_fx.hdr = NULL;
    g_fx.shown = 0;
    g_fx.tries = 0;
}

/* 0 = kein Menue, 1 = Menue offen (Figur steht), 2 = zurueck ins Hauptmenue */
static int st_step(void) {
    if (it_step()) return 1; /* Item-Liste offen */
    if (ng_step()) return 1; /* v52: Ninja-Werkzeuge offen */
    int start = fl_focus() && key(VK_TAB);
    if (!p_get_state) load_real_xinput();
    NhPad pad;
    memset(&pad, 0, sizeof pad);
    if (p_get_state && p_get_state(0, &pad) == ERROR_SUCCESS && (pad.buttons & 0x0010)) start = 1; /* START */
    int edge = start && !g_st.prev;
    g_st.prev = start;
    if (!g_st.obj) {
        int reopen = g_st.reopen;
        g_st.reopen = 0;
        if ((!edge && !reopen) || !g_mm.ok || !g_mm.loader ||
            !((int (*)(void *, const char *))(g_base + 0xc0f9a0))(g_mm.loader, ST_PATH))
            return 0;
        uint8_t *o = ((uint8_t *(*)(size_t, const char *, int))(g_base + RVA_GAME_ALLOC))(0x60, "ninjaheroes.c", __LINE__);
        if (!o) return 0;
        memset(o, 0, 0x60);
        ((void (*)(void *))(g_base + 0x732810))(o);
        void **vt = *(void ***)o;
        nh_msg_scope(NH_MSG_START); /* v44: Ninjas / Team-Formation / Erhoehen (+ Hilfezeile) */
        ((void (*)(void *, int, int, int))vt[4])(o, g_st.sel, g_st.top, 0);
        uint8_t *cb0 = *(uint8_t **)(o + 0x50);
        if (cb0) *(int32_t *)(cb0 + 0x24) = 1; /* v75 (zu spaet: Flash fragt schon in Init) - v75b: g_st_mem_patched */
        g_st.obj = o;
        xh_in(); /* v44: Kopfzeile "Hauptmenue" + Ryo wie Storm 4 Init */
        mlog("Startmenue: geoeffnet (%p, Rueckruf-Objekt %p)", o, *(void **)(o + 0x50));
        return 1;
    }
    void **vt = *(void ***)g_st.obj;
    ((void (*)(void *))vt[3])(g_st.obj);
    uint8_t *cb = *(uint8_t **)(g_st.obj + 0x50);
    if (!cb) { st_close(); return 0; }
    int ret = *(int32_t *)(cb + 0x38), closed = *(int32_t *)(cb + 0x1c), next = *(int32_t *)(cb + 0x18);
    if (ret == 0) {
        mlog("Startmenue: Zurueck zum Hauptmenue bestaetigt");
        st_close();
        return 2;
    }
    if (closed || next != -1) {
        g_st.top = *(int32_t *)(cb + 0x14);
        if (next != -1) {
            g_st.sel = next;
            mlog("Startmenue: Punkt %d gewaehlt%s", next,
                 next == 3 ? " (Item-Liste)" : next == 2 ? " (Ninja-Werkzeuge)" : next == 0 ? " (Ninjas)" : next == 4 ? " (Team-Formation)" : next == 1 ? " (Online Profil)" : " (noch ohne Funktion)");
        }
        st_close();
        if (!g_st_mem_patched) { /* v75b: ohne Patch kein Punkt "Online Profil" -> alte Nummern */
            if (next >= 1) next++;
        }
        if (next == 1) { op_go(); return 0; } /* v75 Online Profil: Hub ausblenden, Karten-Menue 0x1c1 */
        if (next > 1) next--;                /* v75: alte Nummern (0 Ninjas, 1 Werkzeuge, 2 Items, 3 Team, 4 Erhoehen) */
        if (next == 2 && it_open()) return 1; /* sichtbare Liste: 0 Ereignisse, 1 Werkzeuge, 2 Items, 3 Sammlung, 4 Tutorial */
        if (next == 1 && ng_open()) return 1; /* v52 */
        if (next == 0 && nj_open()) return 1; /* v71 */
        if (next == 3) { tf_go(); return 0; }   /* v72 Team-Formation: Hub ausblenden, Auswahl 0x176 */
        return 0;
    }
    return 1;
}
static void fl_camera_shop(void) { /* v50: siehe SHOP_CAM_* */
    g_fl.cam_z += (g_fl.z - g_fl.cam_z) * 0.15f;
    float ez = g_fl.cam_z + SHOP_CAM_H;
    float ey = SHOP_CAM_Y - SHOP_CAM_RAIL_K * (g_fl.y > SHOP_CAM_RAIL_Y0 ? g_fl.y - SHOP_CAM_RAIL_Y0 : 0.0f);
    float dx = g_fl.x - SHOP_CAM_X, dy = g_fl.y - ey, dh = sqrtf(dx * dx + dy * dy);
    if (dh < 1.0f) dh = 1.0f;
    float ry = atan2f(dy, dx) + SHOP_CAM_YAWOFS * FL_PI / 180.0f;
    float rp = atan2f(-SHOP_CAM_H, dh) + SHOP_CAM_FEET * FL_PI / 180.0f;
    g_fl.cam_yaw = fl_angdiff(ry * 180.0f / FL_PI, 0.0f);
    g_fl.cam_cur = dh;
    ((void (*)(float, float, float, float, float, float, float, float))(g_base + 0x5b8580))(
        SHOP_CAM_X, ey, ez, SHOP_CAM_X + cosf(ry) * dh, ey + sinf(ry) * dh, ez + tanf(rp) * dh, SHOP_CAM_FOV, 0.0f);
}
static void fl_camera(void) {
    if (g_area == AREA_SHOP) { fl_camera_shop(); return; }
    float r = g_fl.cam_yaw * FL_PI / 180.0f;
    g_fl.cam_z += (g_fl.z - g_fl.cam_z) * 0.15f; /* weich nachfuehren (Treppen/Gefaelle) */
    float tgt[3] = {g_fl.x, g_fl.y, g_fl.cam_z + FL_CAM_TH};
    /* v82: Neigung - bei cam_pitch 0 genau die alte Lage (600 waagerecht, 205 hoch) */
    float e = atan2f(FL_CAM_H - FL_CAM_TH, FL_CAM_DIST) + g_fl.cam_pitch * FL_PI / 180.0f;
    float d0 = sqrtf(FL_CAM_DIST * FL_CAM_DIST + (FL_CAM_H - FL_CAM_TH) * (FL_CAM_H - FL_CAM_TH));
    float hd = cosf(e) * d0, vd = sinf(e) * d0;
    float eye[3] = {g_fl.x - cosf(r) * hd, g_fl.y - sinf(r) * hd, tgt[2] + vd};
    float fr = col_camera(tgt, eye);
    float want = fr >= 1.0f ? FL_CAM_DIST : fr * FL_CAM_DIST - 20.0f;
    if (want < 40.0f) want = 40.0f;
    if (want < g_fl.cam_cur) g_fl.cam_cur = want;            /* vor Waenden sofort heranruecken */
    else g_fl.cam_cur += (want - g_fl.cam_cur) * 0.08f;     /* danach weich zurueck */
    float k = g_fl.cam_cur / FL_CAM_DIST;
    for (int i = 0; i < 3; i++) { g_fl.eye[i] = tgt[i] + (eye[i] - tgt[i]) * k; g_fl.tgt[i] = tgt[i]; } /* v58 */
    g_fl.cam_set = 1;
    ((void (*)(float, float, float, float, float, float, float, float))(g_base + 0x5b8580))(
        tgt[0] + (eye[0] - tgt[0]) * k, tgt[1] + (eye[1] - tgt[1]) * k, tgt[2] + (eye[2] - tgt[2]) * k,
        tgt[0], tgt[1], tgt[2], FL_CAM_FOV, 0.0f);
}
/* Film-Ueberspringen im Hub aus: Der Hub ist eine Stand-Demo. ccDemoCtrl (0x5bdc20, laeuft solange die Ueberspringen-
   Taste gedrueckt ist) zaehlt [ctrl+0x310] hoch (inc bei 0x5bdf2e) und oeffnet ab 2 s (60 / (30 / Bildrate)) Gesamt-
   Haltezeit den Dialog "Diesen Film wirklich ueberspringen?" ([ctrl+0x2f8]). Der Zaehler wird nur nach dem Dialog
   zurueckgesetzt -> jedes Druecken von Start/Tab im Hub sammelt sich an. ctrl = [[[0x21d7490]+0x238]+0x28] (wie
   ccIsDemoSkip 0x571ea0 -> 0x607ff0). Wir setzen den Zaehler jedes Bild auf 0. */
static void demo_noskip(void) {
    static int checked, ok;
    if (!checked) {
        static const uint8_t inc310[] = {0xff, 0x87, 0x10, 0x03, 0x00, 0x00}, ld[] = {0x48, 0x8b, 0x05, 0xe5, 0x55, 0xc6, 0x01};
        checked = 1;
        ok = !memcmp(g_base + 0x5bdf2e, inc310, sizeof inc310) && !memcmp(g_base + 0x571ea4, ld, sizeof ld);
        if (!ok) mlog("Ueberspringen-Sperre: EXE passt nicht - aus");
    }
    if (!ok) return;
    uint8_t *m = *(uint8_t **)(g_base + 0x21d7490);
    if (!m) return;
    uint8_t *d = *(uint8_t **)(m + 0x238);
    if (!d) return;
    uint8_t *ctrl = *(uint8_t **)(d + 0x28);
    if (ctrl) *(int32_t *)(ctrl + 0x310) = 0;
}
/* ==== v45: laufende Bewohner wie Storm 4 ====
   Storm 4 (NSUNS4.exe 0x4f6cb4): Gebiet sa70a_area01 hat moveMobAreaNum 60 Laeufer, davon 25 auf den festen Laufwegen
   (mobLoiteringRootParam A <-> B), der Rest frei (ccAdvThinkMoveRootManager: Wege zwischen Punktpaaren ueber das
   Navigationsnetz nav_mesh_sa70a_area01); Aussehen/Laufanimation/Tempo aus mobLooksListParam. Die Laufzeit-KI fehlt in
   Connections -> tools/mob_walk.py rechnet die Wege vorab auf dem Storm-4-Netz (A* + Trichter) und schreibt
   nh_walk_gen.h; das Hub-Skript legt die Laeufer als Anm-Objekte an (Laufanimation auf der Stelle, Storm-4-Kurven),
   die DLL schiebt sie hier jedes Bild ueber die nativen Kerne der Skriptbefehle:
   ccSetAnmPosition 0xab1d20 -> 0x5359c0(name, x, y, z) | ccSetAnmRotation 0xab1f90 -> 0x535a70(name, rx, ry, rz) (Grad)
   (beide: Stand-Demo-Verwalter 0x610040(), Objekt per Namens-CRC 0x60ddd0, Knoten [obj+0x70] +0x40 Ort / +0x4c Drehung).
   Tempo = Storm-4-Wert in cm je Bild (an den Fuessen nachgemessen), Drehung = Laufrichtung + 90 Grad (Storm-4-Bewohner
   blicken bei 0 Grad nach -Y), hoechstens WK_TURN Grad je Bild; bei grosser Abweichung (Wende am Laufwegende) geht der
   Laeufer langsamer (cos) - Wenden mit Schritten auf der Stelle. Hoehe: Storm-4-Boden (col_ground), Start = Netzhoehe. */
#include "nh_walk_gen.h"
#define RVA_ANM_POS  0x5359c0
#define RVA_ANM_ROT  0x535a70
#define RVA_ANM_FIND 0x60ddd0
#define WK_TURN 6.0f
typedef struct { int seg, z_ok, gone; float t, x, y, z, yaw; } NhWalker;
/* v82 (Nutzer: "NPCs, die um die Map laufen, erst nach einer gewissen Naehe spawnen - Leistung"): Laeufer weiter als
   WK_FAR von der Figur werden geloescht (ccDeleteAnm 0x535540), naeher als WK_NEAR wieder angelegt (0x534b50 wie
   ccCreateAnmObject: Objekt = Anm = nh_walk_XX aus data/rpg/nh_mob_konoha.xfbin, das Skript laedt die Datei). Der Weg
   laeuft fuer alle weiter (nur Rechnung), Bodenhoehe nur fuer sichtbare. Abstand mit Luecke gegen Flackern.
   v83 (Test v82: "die ploppen auf", Wahl "weiter weg erscheinen"): 80 m an, 90 m weg (vorher 45/55 m). */
#define WK_NEAR 8000.0f
#define WK_FAR  9000.0f
#define WK_FILE "data/rpg/nh_mob_konoha.xfbin"
#define WK_ANM_CREATE 0x534b50
#define WK_ANM_DELETE 0x535540
#define WK_START 2 /* ab Bild 2 der Hub-Szene (Skript hat die Anm-Objekte im ersten Bild angelegt) */
static struct { int checked, ok, inited, frames, diag, hidden, shown; NhWalker w[NH_WALK_N > 0 ? NH_WALK_N : 1]; } g_wk;
static int wk_ok(void) {
    if (!g_wk.checked) {
        static const struct { uint32_t rva; uint8_t b[6]; } F[] = {
            {RVA_ANM_POS, {0x40, 0x53, 0x48, 0x83, 0xec, 0x60}}, {RVA_ANM_ROT, {0x48, 0x8b, 0xc4, 0x53, 0x48, 0x81}},
            {RVA_ANM_FIND, {0x40, 0x53, 0x48, 0x83, 0xec, 0x20}}};
        g_wk.checked = 1; g_wk.ok = NH_WALK_N > 0;
        if (!g_mm_nocheck)
            for (size_t i = 0; i < sizeof F / sizeof F[0]; i++)
                if (memcmp(g_base + F[i].rva, F[i].b, 6)) {
                    g_wk.ok = 0;
                    mlog("Laeufer: EXE-Funktion %x passt nicht - Bewohner bleiben stehen", F[i].rva);
                }
    }
    return g_wk.ok;
}
static void wk_reset(void) { /* Hub-Start (Zustand Load) */
    memset(g_wk.w, 0, sizeof g_wk.w);
    g_wk.inited = 0;
    g_wk.frames = 0;
    g_wk.diag = 0;
    g_wk.hidden = g_wk.shown = 0; /* v82: neue Szene - Skript legt alle wieder an */
}
static float wk_seglen(const NhWalkDef *d, int seg) {
    const float *a = nh_walk_pt[d->first + seg], *b = nh_walk_pt[d->first + seg + 1];
    return sqrtf((b[0] - a[0]) * (b[0] - a[0]) + (b[1] - a[1]) * (b[1] - a[1]));
}
static void wk_init(void) {
    for (int i = 0; i < NH_WALK_N; i++) {
        const NhWalkDef *d = &nh_walk_def[i];
        NhWalker *w = &g_wk.w[i];
        float s = d->start;
        w->seg = 0;
        for (int k = 0; k < 4 * d->n; k++) { /* Startabstand -> Abschnitt (Rundweg) */
            float L = wk_seglen(d, w->seg);
            if (s <= L) break;
            s -= L;
            if (++w->seg >= d->n - 1) w->seg = 0;
        }
        w->t = s;
        const float *a = nh_walk_pt[d->first + w->seg], *b = nh_walk_pt[d->first + w->seg + 1];
        w->yaw = atan2f(b[1] - a[1], b[0] - a[0]) * 180.0f / FL_PI + 90.0f;
        w->z = a[2];
        w->z_ok = 0;
    }
    g_wk.inited = 1;
    mlog("Laeufer: %d Bewohner laufen los", NH_WALK_N);
}
static void wk_diag(void) { /* einmal bei Freilauf-Start: wie viele Laeufer-Objekte hat das Skript angelegt? */
    if (g_wk.diag || g_mm_nocheck) return;
    g_wk.diag = 1;
    uint8_t *sm = ((uint8_t * (*)(void))(g_base + 0x610040))();
    int found = 0;
    for (int i = 0; sm && i < NH_WALK_N; i++)
        if (((void *(*)(void *, const char *))(g_base + RVA_ANM_FIND))(sm, nh_walk_def[i].name)) found++;
    mlog("Laeufer: %d von %d Anm-Objekten gefunden", found, NH_WALK_N);
}
static void wk_step(void) {
    if (!NH_WALK_N || !wk_ok()) return;
    if (!g_wk.inited) wk_init();
    if (g_fl.active) wk_diag();
    g_wk.frames++;
    for (int i = 0; i < NH_WALK_N; i++) {
        const NhWalkDef *d = &nh_walk_def[i];
        NhWalker *w = &g_wk.w[i];
        if (d->n < 2) continue;
        const float *a = nh_walk_pt[d->first + w->seg], *b = nh_walk_pt[d->first + w->seg + 1];
        float L = wk_seglen(d, w->seg);
        float want = L > 0.001f ? atan2f(b[1] - a[1], b[0] - a[0]) * 180.0f / FL_PI + 90.0f : w->yaw;
        float pyaw = w->yaw, dy = fl_angdiff(want, w->yaw);
        if (dy > WK_TURN) dy = WK_TURN;
        if (dy < -WK_TURN) dy = -WK_TURN;
        w->yaw = fl_angdiff(w->yaw + dy, 0.0f);
        float f = cosf(fl_angdiff(want, w->yaw) * FL_PI / 180.0f);
        w->t += d->speed * (f > 0.0f ? f : 0.0f);
        if (w->t >= L) { /* Ecke erreicht: dort anhalten (kein Ueberschiessen - an Wenden liefe er sonst rueckwaerts),
                            naechster Abschnitt des geschlossenen Rundwegs; Nulllaengen ueberspringen */
            w->t = 0.0f;
            for (int k = 0; k < d->n; k++) {
                if (++w->seg >= d->n - 1) w->seg = 0;
                if (wk_seglen(d, w->seg) > 0.001f) break;
            }
            a = nh_walk_pt[d->first + w->seg]; b = nh_walk_pt[d->first + w->seg + 1];
            L = wk_seglen(d, w->seg);
        }
        float u = L > 0.001f ? w->t / L : 0.0f;
        w->x = a[0] + (b[0] - a[0]) * u;
        w->y = a[1] + (b[1] - a[1]) * u;
        /* Hoehe: Storm-4-Boden; Suchfenster ab der letzten Hoehe (Stufen bis COL_STEP_UP), sonst ab der Netzhoehe an
           dieser Stelle (Start, Rampen) - die Netzhoehe fuehrt auch unter Bruecken auf die richtige Ebene */
        float g, guide = a[2] + (b[2] - a[2]) * u;
        { /* v82: nur in der Naehe der Figur */
            float ddx = w->x - g_fl.x, ddy = w->y - g_fl.y, d2 = ddx * ddx + ddy * ddy;
            if (!w->gone && d2 > WK_FAR * WK_FAR) {
                ((void (*)(const char *))(g_base + WK_ANM_DELETE))(d->name);
                w->gone = 1; w->z_ok = 0; g_wk.hidden++;
            } else if (w->gone && d2 < WK_NEAR * WK_NEAR) {
                w->gone = 2; /* gleich unten anlegen (Hoehe erst bestimmen) */
            }
            if (w->gone == 1) { w->z = guide; continue; }
        }
        if ((w->z_ok && col_ground(w->x, w->y, w->z + COL_STEP_UP, &g)) || col_ground(w->x, w->y, guide + 100.0f, &g)) {
            w->z = g; w->z_ok = 1;
        } else {
            w->z = guide; w->z_ok = 0;
        }
        if (w->gone == 2) { /* v82 */
            ((void (*)(const char *, const char *, const char *, float, float, float))(g_base + WK_ANM_CREATE))(
                d->name, WK_FILE, d->name, w->x, w->y, w->z);
            ((void (*)(const char *, float, float, float))(g_base + RVA_ANM_ROT))(d->name, 0.0f, 0.0f, w->yaw);
            w->gone = 0; g_wk.hidden--; g_wk.shown++;
            continue;
        }
        ((void (*)(const char *, float, float, float))(g_base + RVA_ANM_POS))(d->name, w->x, w->y, w->z);
        if (w->yaw != pyaw || g_wk.frames == 1)
            ((void (*)(const char *, float, float, float))(g_base + RVA_ANM_ROT))(d->name, 0.0f, 0.0f, w->yaw);
    }
    if (g_wk.frames % 1800 == 0)
        mlog("Laeufer: %s bei (%.0f, %.0f, %.0f) Blick %.0f - %d von %d in der Naehe sichtbar (%d neu angelegt)",
             nh_walk_def[0].name, g_wk.w[0].x, g_wk.w[0].y, g_wk.w[0].z, g_wk.w[0].yaw, NH_WALK_N - g_wk.hidden, NH_WALK_N,
             g_wk.shown);
}
/* v49: Tuer-Start - sobald das Skript die Figur angelegt hat (danach steht auch seine Kamera), Figur/Blick/Kamera jedes
   Bild auf den Tuer-Punkt (das Konoha-Skript setzt sie an den Hub-Start (0, 1000)). Bildschirm ist dabei noch schwarz
   bzw. blendet ein. Figur-Suche 0x60de90(Stand-Demo-Verwalter, Name) wie ccMoveDemoCast (0x5b9cfd). */
#define RVA_CAST_FIND 0x60de90
static void fl_place(void) {
    uint8_t *sm = ((uint8_t * (*)(void))(g_base + 0x610040))();
    if (!sm || !((void *(*)(void *, const char *))(g_base + RVA_CAST_FIND))(sm, g_hub_code)) return;
    ((void (*)(const char *, float, float, float, int, int))(g_base + 0x5b9c90))(g_hub_code, g_fl.x, g_fl.y, g_fl.z, 0, 0);
    ((void (*)(const char *, float, float, float, int, int))(g_base + 0x5b9e10))(g_hub_code, 0, 0, g_fl.yaw, 0, 0);
    fl_camera();
    if (!g_fl.placed) { g_fl.placed = 1; mlog("Ninja Heroes: Figur an die Tuer gestellt (Bild %d)", g_fl.frames); }
}
/* v49: Tuer-Punkt erreicht (Storm-4-Punkt ..._to_..., Umkreis FL_DOOR_R) -> ausblenden, Szene beenden, anderes Gebiet */
#define FL_DOOR_R 45.0f
static int fl_door(void) {
    float tx = g_area == AREA_SHOP ? NH_DOOR_SHOP_TO_X : NH_DOOR_KONOHA_TO_X;
    float ty = g_area == AREA_SHOP ? NH_DOOR_SHOP_TO_Y : NH_DOOR_KONOHA_TO_Y;
    float tz = g_area == AREA_SHOP ? NH_DOOR_SHOP_TO_Z : NH_DOOR_KONOHA_TO_Z;
    float dx = g_fl.x - tx, dy = g_fl.y - ty;
    if (dx * dx + dy * dy > FL_DOOR_R * FL_DOOR_R || fabsf(g_fl.z - tz) > 150.0f) return 0;
    g_area_next = g_area == AREA_SHOP ? AREA_KONOHA : AREA_SHOP;
    g_fl.leaving = 1;
    if (g_fl.moving) { fl_anim(0); g_fl.moving = 0; }
    ((void (*)(int, int, float, float))(g_base + 0x5c3080))((int)0xFF000000u, 30, 0.0f, 1.0f);
    mlog("Ninja Heroes: Tuer erreicht bei (%.0f, %.0f, %.0f) -> %s - ausblenden", g_fl.x, g_fl.y, g_fl.z,
         g_area_next == AREA_SHOP ? "Bandai-Warenhaus" : "Konoha");
    return 1;
}
/* ==== v51: Kaufen im Bandai-Warenhaus (Nutzer-Entscheidungen 07.12., NOTIZEN "Kaufen im Bandai-Warenhaus") ====
   Ablauf wie Storm 4 (cmn_open_shop): Verkaeuferin mit A ansprechen -> Sprechfenster town_shop_0002 "Willkommen!"
   (Name "Kramladen-Mitarbeiter") -> Storm-4-Ladenmenue shop_cm4.swf (nur "Kaufen", Kopfzeile Titel 6 = Bandai-
   Warenhaus + Ryo) -> Kaufliste shop_lis4.swf (7 Spezialwerkzeuge zu Storm-4-Preisen) -> natives Ja/Nein shop_006
   ("Item-Kauf bestaetigen?") -> Ryo/Items in der Ninja-Heroes-Speicherdatei. Menue zu -> town_shop_0003.
   Sprechfenster = Connections-Stand-Demo-Befehle wie in den Hub-Szenen-Skripten:
     ccSetWindowFrameParam 0x5c0650(id, figur, "auto", 0, 0, 9) (Rahmen 9 ohne Figur; merkt sich nur die Zeiger),
     ccSetDelayedStringCaptionById 0x5c0360(id, 0) (Fenster [0x610040()+0xb8]), ccCloseMwssageWindow 0x5c0010,
     Fenster zu? 0x5d96b0(fenster), ccDeleteAutoStringCaption 0x5c0050. Alle pruefen selbst 0x610060 (Stand-Demo an).
     Nicht die Skript-Warteart (ccSelectScriptWaitTypeForWindow): die stellt den Stand-Demo-Verwalter um (+0x8c = 6) -
     die DLL erkennt A selbst.
   Ladenmenue (ABC unveraendert aus Storm 4): Function-Variablen auf _root.all_nut wie bei der Item-Liste.
     shop_cmn: Initialize() -> 'in' -> SetOpened(true) (Spiel: EnablePad, SetUpKeyHelp, ResetUpScrollHelp) -> OK:
     SetTradeMode(i), SetDesided(true) -> Spiel oeffnet die Liste; Abbrechen ('out') -> SetClosed(true).
     shop_list (Typ 17 = BANDAI: Mehrfach-Kauf; Typ 0-2 waeren Einzelstuecke, nur ohne Besitz): Initialize() ->
     v53: GetFileName(Feld) -> "duel_item/c_bat_*.xfbin" je Laden-Item (Storm-4-Format 0x7338d2 "duel_item/<string />
     .xfbin"), dieselbe Zeichenkette als itemIconLabel, itemIcon 1; die Liste laedt "../"+Name ueber ExtendLoader und
     zeigt sich erst, wenn alle Symbole geladen sind -> nach SH_SHOW_MAX Bildern ohne SetOpened: Liste zu, danach ohne
     Symbole (g_sh_noicons) -> SetOpened(true) (EnablePad, SetUpKeyHelp) -> Links/Rechts SetSelectTradingNum(i, n) -> OK SetSelectEnter(1) (Pad aus) -> nach
     dem Ja: ResetTradeMoney, UpdateMoney, UpdateItem, EnablePad, SetUpKeyHelp; Abbrechen -> SetClosed(true). */
#define RVA_CAP_FRAME   0x5c0650
#define RVA_CAP_SHOW    0x5c0360
#define RVA_CAP_CLOSE   0x5c0010
#define RVA_CAP_DELETE  0x5c0050
#define RVA_WIN_CLOSED  0x5d96b0
#define XH_TITLE_BANDAI 6
#define SH_TYPE_BANDAI  17
#define SH_CAT_USE      5   /* CCD_UI_ITEM_DIALOG_ITEM_CATEGORY_USE_ITEM -> Symbol-Rahmen cmn_item */
#define SH_DISP         7   /* DISP_ITEM_NUM der Kaufliste */
#define SH_CLERK_X      (-400.0f) /* Verkaeuferin nh_shp_00 (build_hub.py build_shop, Storm-4-Platz shop_sa70g_17) */
#define SH_CLERK_Y      (-428.0f)
#define SH_TALK_R       260.0f    /* Ladentisch-Vorderseite x ~ -235 -> ~165 cm */
#define SH_TALK_ANG     100.0f    /* Figur muss ungefaehr zur Verkaeuferin schauen */
#define SH_CAP_MIN      20        /* Bilder, bevor A das Sprechfenster schliesst */
#define SH_MSG_HELLO    "town_shop_0002"
#define SH_MSG_BYE      "town_shop_0003"
#define SH_MSG_CONFIRM  "shop_006"
#define SH_LIST_BASE    100       /* Rueckruf-Index der Kaufliste = 100 + i */
/* v62: alle Kampf-Items mit Preis aus Connections' ItemInfo (Art 0, BATTLE_ITEM76..150; 164..192 sind Doppel, die
   Figuren-Items 151..163/193..203 haben keinen Preis). Die 7 Spezialwerkzeuge (v51) bleiben vorn. */
static const char *const SH_ITEM_IDS[] = {"BATTLE_ITEM81", "BATTLE_ITEM84", "BATTLE_ITEM87", "BATTLE_ITEM90",
    "BATTLE_ITEM93", "BATTLE_ITEM144", "BATTLE_ITEM150",
    "BATTLE_ITEM76", "BATTLE_ITEM77", "BATTLE_ITEM78", "BATTLE_ITEM82", "BATTLE_ITEM83", "BATTLE_ITEM96",
    "BATTLE_ITEM99", "BATTLE_ITEM102", "BATTLE_ITEM105", "BATTLE_ITEM108", "BATTLE_ITEM111", "BATTLE_ITEM114",
    "BATTLE_ITEM117", "BATTLE_ITEM120", "BATTLE_ITEM123", "BATTLE_ITEM126", "BATTLE_ITEM131", "BATTLE_ITEM134",
    "BATTLE_ITEM137", "BATTLE_ITEM139", "BATTLE_ITEM141", "BATTLE_ITEM147"};
#define SH_N ((int)(sizeof SH_ITEM_IDS / sizeof SH_ITEM_IDS[0]))
static const char *const SH_CMN_FN[] = {"GetShopType", "GetTradeType", "GetTradeMode", "SetTradeMode", "GetBarNum",
    "GetBarString1", "GetBarString2", "GetBarString3", "GetBarString4", "GetBarString5", "GetBarString6", "GetBarString7",
    "GetBarString8", "SetClosed", "SetOpened", "SetStartClose", "SetDesided"};
#define SH_CMN_N ((int)(sizeof SH_CMN_FN / sizeof SH_CMN_FN[0]))
static const char *const SH_LIST_FN[] = {"GetShopType", "GetTradeMode", "GetWindowStringItem", "GetWindowStringPrice",
    "GetWindowStringNum", "GetWindowStringPossNum", "GetWindowStringToTalMoney", "GetWindowStringMoney",
    "GetWindowStringSoldOut", "GetItemData", "GetItemNum", "GetTotalMoney", "SetClosed", "SetOpened", "SetStartClose",
    "SetDesided", "SetSelectEnter", "SetSelectTradingNum", "GetFileName", "SetSingleEnter", "DisableNewIcon"};
#define SH_LIST_N ((int)(sizeof SH_LIST_FN / sizeof SH_LIST_FN[0]))
/* Storm-4-Texte (deutsch, wie NSUNS4: shop_001, Kopf der Kaufliste) */
static const char *const SH_LIST_TXT[7] = {"Items", "Preis", "Kauf", "Anzahl", "Gesamtbetrag", "Ryo", "Ausverkauft"};
#define SH_TXT_BUY "Kaufen"
enum { SH_IDLE = 0, SH_HELLO, SH_CMN_LOAD, SH_CMN, SH_LIST_LOAD, SH_LIST, SH_CONFIRM, SH_BYE };
static struct {
    int state, prev_a, tries, cap, cap_frames;
    uint8_t *cmn, *list, *dlg;
    int cmn_opened, cmn_closed, cmn_desided, list_opened, list_closed, list_enter; /* aus den Rueckrufen */
    int cart[SH_N];                  /* Kaufanzahl je Laden-Item (SetSelectTradingNum) */
    unsigned called_cmn, called_list; /* Log beim 1. Aufruf je Rueckruf */
    int list_shown, list_wait;        /* v53: erstes SetOpened der Kaufliste / Bilder seit Initialize */
} g_sh;
static int g_sh_noicons; /* v53: Symbole kamen einmal nicht -> Kaufliste ohne Symbole (bleibt bis Spielende) */
#define SH_SHOW_MAX 600   /* ~10 s */
static const char *sh_icon(int i, char *buf, size_t n) {
    snprintf(buf, n, "duel_item/%s.xfbin", NH_ITEMS[i].key);
    return buf;
}
static struct { int checked, ok; } g_cap;
static int sh_item(int k) { /* NH_ITEMS-Index des k-ten Laden-Items, -1 = keins */
    static int idx[SH_N], done;
    if (!done) {
        for (int j = 0; j < SH_N; j++) idx[j] = inv_find(SH_ITEM_IDS[j]);
        done = 1;
    }
    return k >= 0 && k < SH_N ? idx[k] : -1;
}
static int sh_total(void) {
    int t = 0;
    for (int k = 0; k < SH_N; k++) {
        int i = sh_item(k);
        if (i >= 0) t += g_sh.cart[k] * NH_ITEMS[i].buy;
    }
    return t;
}
/* ---- Sprechfenster ---- */
static int sh_cap_ok(void) {
    static const struct { uint32_t rva; uint8_t b[6]; } F[] = {
        {RVA_CAP_FRAME, {0x48, 0x89, 0x5c, 0x24, 0x10, 0x48}}, {RVA_CAP_SHOW, {0x48, 0x89, 0x5c, 0x24, 0x10, 0x56}},
        {RVA_CAP_CLOSE, {0x48, 0x83, 0xec, 0x28, 0xe8, 0x47}}, {RVA_CAP_DELETE, {0x48, 0x83, 0xec, 0x28, 0xe8, 0x07}},
        {RVA_WIN_CLOSED, {0x48, 0x89, 0x5c, 0x24, 0x08, 0x48}}};
    if (!g_cap.checked) {
        g_cap.checked = 1; g_cap.ok = 1;
        if (!g_mm_nocheck)
            for (size_t i = 0; i < sizeof F / sizeof F[0]; i++)
                if (memcmp(g_base + F[i].rva, F[i].b, 6)) {
                    g_cap.ok = 0;
                    mlog("Laden: Sprechfenster-Funktion %x passt nicht - ohne Sprechfenster", F[i].rva);
                }
    }
    return g_cap.ok;
}
static uint8_t *sh_cap_win(void) {
    uint8_t *m = ((uint8_t *(*)(void))(g_base + RVA_FX_MGR))(), *w = NULL;
    if (m) safe_read(m + 0xb8, &w, 8);
    return w;
}
static int sh_cap_begin(const char *key) {
    if (!sh_cap_ok()) return 0;
    if (!((uint8_t (*)(void))(g_base + RVA_FX_ON))()) { mlog("Laden: Stand-Demo nicht aktiv - ohne Sprechfenster"); return 0; }
    ((void (*)(const char *, const char *, const char *, int, int, int))(g_base + RVA_CAP_FRAME))(key, "", "auto", 0, 0, 9);
    ((void (*)(const char *, int))(g_base + RVA_CAP_SHOW))(key, 0);
    uint8_t *w = sh_cap_win();
    void *w178 = NULL;
    if (w) safe_read(w + 0x178, &w178, 8);
    mlog("Laden: Sprechfenster %s (Fenster %p, +0x178 %p)", key, w, w178);
    g_sh.cap = 1;
    g_sh.cap_frames = 0;
    return 1;
}
/* 1 = Sprechfenster noch da, 0 = geloescht */
static int sh_cap_step(int a_edge) {
    if (!g_sh.cap) return 0;
    g_sh.cap_frames++;
    if (g_sh.cap == 1) {
        if (!a_edge || g_sh.cap_frames < SH_CAP_MIN) return 1;
        ((void (*)(void))(g_base + RVA_CAP_CLOSE))();
        g_sh.cap = 2;
        g_sh.cap_frames = 0;
        return 1;
    }
    uint8_t *w = sh_cap_win();
    int closed = !w || ((uint8_t (*)(void *))(g_base + RVA_WIN_CLOSED))(w) != 0;
    if (!closed && g_sh.cap_frames < 90) return 1;
    if (!closed) mlog("Laden: Sprechfenster schliesst nicht (90 Bilder) - geloescht");
    ((void (*)(void))(g_base + RVA_CAP_DELETE))();
    g_sh.cap = 0;
    mlog("Laden: Sprechfenster zu (nach %d Bildern)", g_sh.cap_frames);
    return 0;
}
/* ---- Filme (wie it_open/it_free) ---- */
static uint8_t *sh_film_open(const char *path) {
    if (!g_mm.loader || !((int (*)(void *, const char *))(g_base + 0xc0f9a0))(g_mm.loader, path)) {
        mlog("Laden: %s noch nicht geladen", path);
        return NULL;
    }
    uint8_t *ui = ((uint8_t *(*)(size_t, const char *, int))(g_base + RVA_GAME_ALLOC))(0x60, "ninjaheroes.c", __LINE__);
    if (!ui) return NULL;
    memset(ui, 0, 0x60);
    ((void (*)(void *))(g_base + 0x72b060))(ui);
    void *h = NULL;
    ((void *(*)(void *, void **, const char *, int, int, int))(g_base + 0x72b870))(ui, &h, path, 1, 4, 0);
    if (h) ((void (*)(void *))(g_base + 0xea5e70))(h);
    g_sh.tries = 0;
    mlog("Laden: %s angelegt (UI %p)", path, ui);
    return ui;
}
static void sh_film_free(uint8_t **ui, const char *path) {
    if (!*ui) return;
    ((void (*)(void *, const char *))(g_base + 0x72bb50))(*ui, path);
    void **vt = *(void ***)*ui;
    ((void (*)(void *, int))vt[0])(*ui, 1);
    *ui = NULL;
}
static void sh_inv(uint8_t *ui, const char *path, const char *fn) {
    if (!ui) return;
    ((void (*)(void *, const char *, const char *, const char *, void *, void *, int))(g_base + 0x72c5d0))(
        ui, path, "_root.all_nut", fn, NULL, NULL, 0);
}
static int sh_ready(uint8_t *ui, const char *path, const char *child) { /* v35-Regel: erst wenn die Kinder stehen */
    void *film = ui ? ui_movie(ui, path) : NULL;
    if (!film) return 0;
    GfxVal c;
    gv(&c, 0);
    ((void (*)(void *, GfxVal *, const char *))(g_base + 0xea5d40))(film, &c, child);
    int r = gv_isobj(&c);
    gv_free(&c);
    return r;
}
static void sh_call(void *self, uint8_t *p);
static void sh_dtor(void *self, unsigned flags) { (void)self; (void)flags; }
static void *g_sh_vt[2] = {(void *)sh_dtor, (void *)sh_call};
static struct { void **vt; volatile int32_t rc, pad; uint8_t rest[0x38]; } g_sh_handler = {g_sh_vt, 0x40000000, 0, {0}};
static int sh_register(uint8_t *ui, const char *path, const char *const *names, int n, int base) {
    void *film = ui_movie(ui, path);
    if (!film) return 0;
    GfxVal obj;
    gv(&obj, 0);
    ((void (*)(void *, GfxVal *, const char *))(g_base + 0xea5d40))(film, &obj, "_root.all_nut");
    if (!gv_isobj(&obj)) { gv_free(&obj); return 0; }
    int ok = 0;
    for (int i = 0; i < n; i++) {
        GfxVal fv;
        gv(&fv, 0);
        ((void (*)(void *, GfxVal *, void *, void *))(g_base + 0xea5d00))(film, &fv, &g_sh_handler, (void *)(intptr_t)(base + i));
        ok += obj_set(&obj, names[i], &fv);
        gv_free(&fv);
    }
    gv_free(&obj);
    mlog("Laden: %s - %d/%d Funktionen gesetzt (nach %d Bildern)", strrchr(path, '/') + 1, ok, n, g_sh.tries);
    return 1;
}
/* GetItemData(start, m_ItemInfo): Felder wie NSUNS4 (0x201d4e..: isNew, itemName, category, itemIcon, itemIconLabel,
   itemMoney, itemBuyNum, itemNum, itemDescription, isBuySell; Zahlen als Ganzzahl) */
static void sh_fill(GfxVal *args, unsigned argc) {
    if (argc < 2 || !gv_isobj(&args[1])) return;
    int start = gv_int(&args[0]);
    for (int j = 0; j < SH_DISP; j++) {
        GfxVal e;
        if (!arr_get(&args[1], j, &e)) continue;
        int k = start + j, i = sh_item(k);
        obj_set_bool(&e, "isNew", 0);
        obj_set_str(&e, "itemName", i >= 0 ? NH_ITEMS[i].name : "");
        obj_set_int(&e, "category", i >= 0 ? SH_CAT_USE : 0);
        char ic[96];
        int sym = i >= 0 && !g_sh_noicons;
        obj_set_int(&e, "itemIcon", sym ? 1 : 0);
        obj_set_str(&e, "itemIconLabel", sym ? sh_icon(i, ic, sizeof ic) : "");
        obj_set_int(&e, "itemMoney", i >= 0 ? NH_ITEMS[i].buy : 0);
        obj_set_int(&e, "itemBuyNum", i >= 0 ? g_sh.cart[k] : 0);
        obj_set_int(&e, "itemNum", i >= 0 ? g_inv[i] : 0);
        obj_set_str(&e, "itemDescription", i >= 0 ? NH_ITEMS[i].desc : "");
        obj_set_bool(&e, "isBuySell", i >= 0);
        gv_free(&e);
    }
}
static void sh_call(void *self, uint8_t *p) {
    (void)self;
    GfxVal *ret = *(GfxVal **)p, *args = *(GfxVal **)(p + 0x20);
    unsigned argc = *(uint32_t *)(p + 0x28);
    int idx = (int)*(intptr_t *)(p + 0x30);
    void (*num)(GfxVal *, double) = (void (*)(GfxVal *, double))(g_base + 0x10d7c0);
    void (*str)(GfxVal *, const char *) = (void (*)(GfxVal *, const char *))(g_base + 0x1a6780);
    int a0 = argc && args ? gv_int(&args[0]) : 0, a1 = argc > 1 && args ? gv_int(&args[1]) : 0;
    if (idx < SH_LIST_BASE) { /* shop_cmn */
        if (idx >= 0 && idx < SH_CMN_N && !(g_sh.called_cmn & (1u << idx))) {
            g_sh.called_cmn |= 1u << idx;
            mlog("Laden: Menue ruft %s (%u Argumente, %d)", SH_CMN_FN[idx], argc, a0);
        }
        switch (idx) {
        case 0: if (ret) num(ret, SH_TYPE_BANDAI); break; /* GetShopType */
        case 1: case 2: if (ret) num(ret, 0); break;      /* GetTradeType = BUY_ONRY, GetTradeMode = BUY */
        case 4: if (ret) num(ret, 1); break;              /* GetBarNum: nur "Kaufen" */
        case 5: if (ret) str(ret, SH_TXT_BUY); break;     /* GetBarString1 */
        case 6: case 7: case 8: case 9: case 10: case 11: case 12: if (ret) str(ret, ""); break;
        case 13: if (a0) g_sh.cmn_closed = 1; break;      /* SetClosed */
        case 14: if (a0) g_sh.cmn_opened = 1; break;      /* SetOpened */
        case 16: if (a0) g_sh.cmn_desided = 1; break;     /* SetDesided */
        default: break;                                    /* SetTradeMode, SetStartClose */
        }
        return;
    }
    idx -= SH_LIST_BASE;
    if (idx >= 0 && idx < SH_LIST_N && !(g_sh.called_list & (1u << idx))) {
        g_sh.called_list |= 1u << idx;
        mlog("Laden: Kaufliste ruft %s (%u Argumente, %d)", SH_LIST_FN[idx], argc, a0);
    }
    switch (idx) {
    case 0: if (ret) num(ret, SH_TYPE_BANDAI); break;    /* GetShopType */
    case 1: if (ret) num(ret, 0); break;                 /* GetTradeMode = BUY */
    case 2: case 3: case 4: case 5: case 6: case 7: case 8: if (ret) str(ret, SH_LIST_TXT[idx - 2]); break;
    case 9: sh_fill(args, argc); break;                  /* GetItemData */
    case 10: if (ret) num(ret, SH_N); break;             /* GetItemNum */
    case 11: if (ret) num(ret, g_ryo); break;            /* GetTotalMoney */
    case 12: if (a0) g_sh.list_closed = 1; break;        /* SetClosed */
    case 13: if (a0) g_sh.list_opened = g_sh.list_shown = 1; break; /* SetOpened */
    case 16: if (a0) g_sh.list_enter = a0; break;        /* SetSelectEnter */
    case 17:                                             /* SetSelectTradingNum(Nr., Anzahl) */
        if (a0 >= 0 && a0 < SH_N) g_sh.cart[a0] = a1 < 0 ? 0 : a1 > 99 ? 99 : a1;
        break;
    case 18:                                             /* GetFileName(Feld) */
        if (argc && args && gv_isobj(&args[0]) && !g_sh_noicons) {
            int n = 0;
            for (int k = 0; k < SH_N; k++) {
                int i = sh_item(k);
                if (i < 0) continue;
                char ic[96];
                GfxVal v;
                gv_str(&v, sh_icon(i, ic, sizeof ic));
                n += arr_set(&args[0], n, &v);
            }
            mlog("Laden: GetFileName - %d Symbol-Dateien", n);
        }
        break;
    default: break; /* SetStartClose, SetDesided, SetSingleEnter, DisableNewIcon */
    }
}
static void sh_end(void) {
    if (g_msg_scope & NH_MSG_SHOP) nh_msg_scope(0);
    g_sh.state = SH_IDLE;
    mlog("Laden: Gespraech beendet (%d Ryo)", g_ryo);
}
static int sh_bye(void) { /* Menue zu -> "Danke, und komm bald wieder!" */
    if (sh_cap_begin(SH_MSG_BYE)) { g_sh.state = SH_BYE; return 1; }
    sh_end();
    return 0;
}
static int sh_cmn_open(void) {
    g_sh.cmn = sh_film_open(SH_CMN_PATH);
    if (!g_sh.cmn) return sh_bye();
    g_sh.cmn_opened = g_sh.cmn_closed = g_sh.cmn_desided = 0;
    g_sh.state = SH_CMN_LOAD;
    return 2;
}
/* v82 (Nutzer-Bild Test v81: "zwei Menues ueberlappen"): shop_cm4 laesst all_top (Menueleiste "Kaufen") nach SetDesided
   stehen; die Kaufliste liegt auf derselben Ebene darunter. Solange die Liste offen ist, Leiste unsichtbar. */
static int g_sh_top_hidden;
static void sh_cmn_top(int vis) {
    if (!g_sh.cmn) return;
    GfxVal v;
    gv_bool(&v, vis);
    ((void (*)(void *, const char *, const char *, const char *, void *))(g_base + RVA_UI_SET))(g_sh.cmn, SH_CMN_PATH,
        "_root.all_nut.all_top", "visible", &v);
    g_sh_top_hidden = !vis;
    mlog("Laden: Menueleiste %s", vis ? "wieder sichtbar" : "ausgeblendet (Kaufliste offen)");
}
static void sh_cmn_resume(void) { /* Kaufliste zu: Menue wieder bedienbar (wie nach SetOpened) */
    if (g_sh_top_hidden) sh_cmn_top(1); /* v82 */
    sh_inv(g_sh.cmn, SH_CMN_PATH, "EnablePad");
    sh_inv(g_sh.cmn, SH_CMN_PATH, "SetUpKeyHelp");
    sh_inv(g_sh.cmn, SH_CMN_PATH, "ResetUpScrollHelp");
}
static void sh_list_resume(void) {
    sh_inv(g_sh.list, SH_LIST_PATH, "EnablePad");
    sh_inv(g_sh.list, SH_LIST_PATH, "SetUpKeyHelp");
}
static void sh_buy(void) {
    int total = sh_total(), n = 0;
    if (total <= 0 || total > g_ryo) { mlog("Laden: Kauf nicht moeglich (%d Ryo, %d vorhanden)", total, g_ryo); return; }
    for (int k = 0; k < SH_N; k++) {
        int i = sh_item(k);
        if (i < 0 || g_sh.cart[k] <= 0) continue;
        g_inv[i] += g_sh.cart[k];
        if (g_inv[i] > 99) g_inv[i] = 99;
        n += g_sh.cart[k];
        mlog("Laden:   %s +%d -> %d", NH_ITEMS[i].id, g_sh.cart[k], g_inv[i]);
    }
    g_ryo -= total;
    inv_save();
    memset(g_sh.cart, 0, sizeof g_sh.cart);
    xh_money();
    sh_inv(g_sh.list, SH_LIST_PATH, "ResetTradeMoney");
    sh_inv(g_sh.list, SH_LIST_PATH, "UpdateMoney");
    sh_inv(g_sh.list, SH_LIST_PATH, "UpdateItem");
    mlog("Laden: gekauft - %d Items fuer %d Ryo, noch %d Ryo", n, total, g_ryo);
}
static int sh_a_pressed(void) {
    int a = fl_focus() && key(VK_RETURN);
    if (!p_get_state) load_real_xinput();
    NhPad pad;
    memset(&pad, 0, sizeof pad);
    if (p_get_state && p_get_state(0, &pad) == ERROR_SUCCESS && (pad.buttons & 0x1000)) a = 1; /* XINPUT_GAMEPAD_A */
    return a;
}
/* jedes Freilauf-Bild vor dem Startmenue: 0 = nichts (Figur frei), 1 = Sprechfenster (Figur steht),
   2 = Ladenmenue offen (Figur steht, Unschaerfe + Kopfzeile, Minimap/Lebensanzeige zu) */
static int sh_step(void) {
    if (g_area != AREA_SHOP) { if (g_sh.state) sh_free(); return 0; }
    int a = sh_a_pressed(), edge = a && !g_sh.prev_a;
    g_sh.prev_a = a;
    switch (g_sh.state) {
    case SH_IDLE: {
        if (!edge || g_st.obj || g_it.state || !g_fl.active) return 0;
        float dx = SH_CLERK_X - g_fl.x, dy = SH_CLERK_Y - g_fl.y;
        if (dx * dx + dy * dy > SH_TALK_R * SH_TALK_R) return 0;
        float want = atan2f(dy, dx) * 180.0f / FL_PI;
        if (fabsf(fl_angdiff(want, g_fl.yaw)) > SH_TALK_ANG) return 0;
        if (g_fl.moving) { fl_anim(0); g_fl.moving = 0; }
        g_fl.yaw = fl_angdiff(want, 0.0f); /* zur Verkaeuferin drehen */
        ((void (*)(const char *, float, float, float, int, int))(g_base + 0x5b9e10))(g_hub_code, 0, 0, g_fl.yaw, 0, 0);
        inv_load();
        memset(g_sh.cart, 0, sizeof g_sh.cart);
        g_sh.called_cmn = g_sh.called_list = 0;
        g_sh.list_opened = g_sh.list_closed = g_sh.list_enter = 0;
        nh_msg_scope(NH_MSG_SHOP); /* town_shop_0002/0003 + Sprechername + MSG_PrevPage bis zum Ende des Gespraechs */
        mlog("Laden: Verkaeuferin angesprochen bei (%.0f, %.0f), Abstand %.0f, Blick %.0f, %d Ryo", g_fl.x, g_fl.y,
             sqrtf(dx * dx + dy * dy), g_fl.yaw, g_ryo);
        if (sh_cap_begin(SH_MSG_HELLO)) { g_sh.state = SH_HELLO; return 1; }
        return sh_cmn_open();
    }
    case SH_HELLO:
        if (sh_cap_step(edge)) return 1;
        return sh_cmn_open();
    case SH_CMN_LOAD:
        if (g_sh.tries < 2 || !sh_ready(g_sh.cmn, SH_CMN_PATH, "_root.all_nut.all_top") ||
            !sh_register(g_sh.cmn, SH_CMN_PATH, SH_CMN_FN, SH_CMN_N, 0)) {
            if (++g_sh.tries < 300) return 2;
            mlog("Laden: shop_cm4 antwortet nicht - Menue zu");
            sh_film_free(&g_sh.cmn, SH_CMN_PATH);
            return sh_bye();
        }
        sh_inv(g_sh.cmn, SH_CMN_PATH, "Initialize");
        xh_in_title(XH_TITLE_BANDAI);
        g_sh.state = SH_CMN;
        mlog("Laden: Menue Initialize()");
        return 2;
    case SH_CMN:
        if (g_sh.cmn_opened) { g_sh.cmn_opened = 0; sh_cmn_resume(); }
        if (g_sh.cmn_desided) {
            g_sh.cmn_desided = 0;
            sh_inv(g_sh.cmn, SH_CMN_PATH, "DisablePad");
            sh_cmn_top(0); /* v82 */
            g_sh.list = sh_film_open(SH_LIST_PATH);
            if (!g_sh.list) { sh_cmn_resume(); return 2; }
            g_sh.list_opened = g_sh.list_closed = g_sh.list_enter = 0;
            g_sh.state = SH_LIST_LOAD;
            return 2;
        }
        if (g_sh.cmn_closed) {
            g_sh.cmn_closed = 0;
            sh_film_free(&g_sh.cmn, SH_CMN_PATH);
            xh_out();
            mlog("Laden: Menue geschlossen");
            return sh_bye();
        }
        return 2;
    case SH_LIST_LOAD:
        if (g_sh.tries < 2 || !sh_ready(g_sh.list, SH_LIST_PATH, "_root.all_nut.all_list") ||
            !sh_register(g_sh.list, SH_LIST_PATH, SH_LIST_FN, SH_LIST_N, SH_LIST_BASE)) {
            if (++g_sh.tries < 300) return 2;
            mlog("Laden: shop_lis4 antwortet nicht - zurueck ins Menue");
            sh_film_free(&g_sh.list, SH_LIST_PATH);
            sh_cmn_resume();
            g_sh.state = SH_CMN;
            return 2;
        }
        sh_inv(g_sh.list, SH_LIST_PATH, "Initialize");
        g_sh.list_shown = g_sh.list_wait = 0;
        g_sh.state = SH_LIST;
        mlog("Laden: Kaufliste Initialize() (%d Items, %d Ryo)", SH_N, g_ryo);
        return 2;
    case SH_LIST:
        if (!g_sh.list_shown && ++g_sh.list_wait > SH_SHOW_MAX) { /* v53: Symbole nicht geladen -> ohne Symbole */
            mlog("Laden: Kaufliste nach %d Bildern nicht sichtbar (Symbole?) - zurueck ins Menue, ab jetzt ohne Symbole",
                 g_sh.list_wait);
            g_sh_noicons = 1;
            sh_film_free(&g_sh.list, SH_LIST_PATH);
            memset(g_sh.cart, 0, sizeof g_sh.cart);
            sh_cmn_resume();
            g_sh.state = SH_CMN;
            return 2;
        }
        if (g_sh.list_opened) { g_sh.list_opened = 0; sh_list_resume(); }
        if (g_sh.list_enter) {
            int e = g_sh.list_enter, total = sh_total();
            g_sh.list_enter = 0;
            mlog("Laden: Kauf gewaehlt (%d) - %d Ryo, vorhanden %d", e, total, g_ryo);
            if (e == 1 && total > 0 && total <= g_ryo) {
                g_sh.dlg = nh_dialog_open(SH_MSG_CONFIRM); /* "Item-Kauf bestaetigen?" Ja/Nein */
                if (g_sh.dlg) { g_sh.state = SH_CONFIRM; return 2; }
                mlog("Laden: Ja/Nein-Fenster nicht angelegt - Kauf ohne Rueckfrage");
                sh_buy();
            }
            sh_list_resume();
        }
        if (g_sh.list_closed) {
            g_sh.list_closed = 0;
            sh_film_free(&g_sh.list, SH_LIST_PATH);
            memset(g_sh.cart, 0, sizeof g_sh.cart);
            sh_cmn_resume();
            g_sh.state = SH_CMN;
            mlog("Laden: Kaufliste geschlossen");
        }
        return 2;
    case SH_CONFIRM: {
        if (*(int32_t *)(g_sh.dlg + 0x1d4) != 3) return 2; /* Fenster offen */
        int r = *(int32_t *)(g_sh.dlg + 0x1d0);
        nh_dialog_free(g_sh.dlg);
        g_sh.dlg = NULL;
        if (r == 0) sh_buy();
        else mlog("Laden: Kauf nicht bestaetigt (%d = %s)", r, r == 1 ? "Nein" : "Zurueck");
        sh_list_resume();
        g_sh.state = SH_LIST;
        return 2;
    }
    case SH_BYE:
        if (sh_cap_step(edge)) return 1;
        sh_end();
        return 0;
    default:
        sh_free();
        return 0;
    }
}
static void sh_free(void) {
    g_sh_top_hidden = 0; /* v82 */
    int st = g_sh.state;
    if (g_sh.dlg) nh_dialog_free(g_sh.dlg);
    sh_film_free(&g_sh.list, SH_LIST_PATH);
    sh_film_free(&g_sh.cmn, SH_CMN_PATH);
    if (g_sh.cap && sh_cap_ok()) {
        ((void (*)(void))(g_base + RVA_CAP_CLOSE))();
        ((void (*)(void))(g_base + RVA_CAP_DELETE))();
    }
    if (g_msg_scope & NH_MSG_SHOP) nh_msg_scope(0);
    memset(&g_sh, 0, sizeof g_sh);
    if (st) mlog("Laden: aufgeraeumt (Zustand %d)", st);
}
/* ==== v54: Ninja Battles Schritt 1 (Nutzer-Entscheidungen 07.12., NOTIZEN "v54") ====
   Ein fester Test-Herausforderer (Kakashi 2kks, Figur 18) steht in Konoha 7 m links vor dem Hub-Start. Die DLL legt ihn
   an, sobald das Skript die Hub-Figur angelegt hat (Stand-Demo-Kerne der Lua-Befehle: ccCreateCastByChunk 0x5b98f0,
   ccMoveDemoCast 0x5b9c90, ccMoveDemoCastDirection 0x5b9e10, ccSetCastIsEntryFootEffect 0x5bb4e0,
   ccSetCastMotionWithInterpolation 0x5bc070, ResetDynamics 0x5b9340; Dateien laedt das Konoha-Ladeskript, build_hub.py
   NB_LOAD: Connections-Modell + Revolution-Steh-Animation 2kksnut0).
   A (nah, zugewandt) -> natives Ja/Nein (ccUiFlashDialog) "Herausforderung annehmen?" (Storm-4-Text).
   Ja -> Stelle merken, ausblenden, 0x14a -> End (wie Hub-Verlassen), die Szene schliesst sich selbst (Test v54: das
   0x14a-Update laeuft im End-Zustand nicht mehr) -> 0x3 Betreten: Hub-Oberflaeche frei (v55, wie beim Gebietswechsel)
   -> 0x3 Update fordert den Kampf an wie ccChangeBrtStoryBattleById (0x571420):
     Demo-Instanz frei 0x608c50([[0x21d7490]+0x238]), Eigenschaften BattleSelectParam + advBtlSelParam (nh_prop_create),
     Vorlage BATTLE_SURVIVAL_17 ueber 0x572480(name, Missionen) (battleParam: ohne Bedingungen/Missionen, STAGE_SD62A),
     dann advBtlSelParam: +0 Zeit -1 (ohne Limit), +0x590 Stage-Kennung STAGE_SD62A, +0x594 Typ 3 (wie NORMAL_BATTLE der
     Abenteuer-Kaempfe), Plaetze ueber 0x94cde0 (Team +0xF0 Spieler = Hub-Kind mit Kostuem, +0x340 Gegner = Kakashi, keine
     Unterstuetzer; Felder +0x20/+0x28/+0x08 bleiben wie die Vorlage sie setzt),
     Szenen-Auftrag 0x15c mit Parameter (Klasse 0x17742c0, 0x48 Byte, +0x18 = -1, +0x24 = 1 = Modus "Abenteuer": am Ende
     POP mit Parameter zurueck auf 0x3). 0x15d kopiert advBtlSelParam -> BattleSelectParam; Spieler gesetzt -> keine Auswahl.
   v55 (Absturz v54 im Kampf-Ladebild 0x826ad9 -> 0x1273770 mit NULL+0x10): 0x3 legt in ccStateBattleModeSelect::Initialize
   (0x8788b0) den ccSurvivalManager [0x21bcea0] an und baut ihn erst im Finalize 0x878560 ab. Das VS-Ladebild duel_terms
   (0x826780) haelt jeden Kampf fuer Survival, solange es ihn gibt (kein Turnier/Liga), und sucht dessen aktuellen
   Survival-Namen -> nicht gefunden -> NULL. Echte Abenteuer-Kaempfe laufen ohne 0x3, also ohne den Verwalter. Darum
   waehrend des Kampfs [0x21bcea0] = NULL (gemerkt in g_nb.surv) und zurueck: nach dem Kampf (0x3 Betreten), bei
   nb_abort und vor dem 0x3-Finalize (Vorschalthaken, Finalize liest ihn ohne NULL-Pruefung 0x70c2f0).
   0x3 Betreten (vorher 0x15c): Ergebnis-Parameter protokollieren, Eigenschaften weg, Auswahl-Hintergrund aus, Hub-Szene
   neu wie beim Gebietswechsel, Spieler an der gemerkten Stelle. Der Herausforderer ist danach weg (Sieg wie Niederlage,
   Entscheidung "zurueck, Gegner springt weg"), bis der Hub neu startet. */
/* v61: zufaellige Herausforderer (Nutzerwunsch nach Test v58, Auswahl "Alle"): Pool aus build_hub.py/tools/nb_pool.py
   (spielbar in Connections + Connections-Modell + passende Revolution-Steh-Animation, ggf. Zubehoer-Datei <code>acc1).
   Je Hub-Besuch wuerfelt nb_files_ready eine Figur (nie die eigene Hub-Figur) und laedt Modell, Steh-Animation und
   Zubehoer selbst ueber den Ressourcenverwalter (0x10b2d30, wie ScriptLoadXfbin; fertig? 0x10b2a20 wie
   ScriptIsLoadedXfbin); erst dann wird sie angelegt. Entladen (0x10b3100) erst, wenn die alte Hub-Szene sicher weg ist:
   beim Wuerfeln einer anderen Figur (naechster Besuch) und nach dem Kampf (Herausforderer bleibt weg). */
/* nh_nb_pool_gen.h: v71 weiter oben eingebunden (Menue "Ninjas") */
#define NB_CODE        (g_nb.code)
#define NB_CHARA       (nb_pool[g_nb.pick - 1].id)
#define NB_FILE        (g_nb.file)
#define NB_CHUNK       (g_nb.chunk)
#define NB_IDLE_FILE   (g_nb.idle)
#define NB_IDLE_ANM    (g_nb.anm)
#define RVA_RES_IS_LOADED 0x10b2a20
#define NB_LOAD_WAIT   1200        /* 20 s */
#define NB_X           (-250.0f)   /* > 6 m von Bewohnern und Laufwegen (build_hub.py build_mobs / nh_walk_gen.h) */
#define NB_Y           1700.0f
#define NB_LOOK_X      0.0f        /* Blick zum Hub-Start (build_hub.py POS) */
#define NB_LOOK_Y      1000.0f
#define NB_TALK_R      220.0f
#define NB_TALK_ANG    100.0f
#define NB_BODY_R      60.0f       /* Spieler laeuft nicht durch den Herausforderer */
#define NB_MSG_ASK     "nh_nb_ask"
#define NB_TEMPLATE    "BATTLE_SURVIVAL_17"
#define NB_STAGE       "STAGE_SD62A"
#define NB_TYPE        3
/* v60: Kampfvorgaben (duel_terms) - Online-Rang 1..40 wie icon_rank_bp (nut_rank_icon.setRank: Rang (n-1)/4, Stufe (n-1)%4);
   CPU-Staerke advBtlSelParam+0x5a4 (0x939440 -> [0x21c9460]+0xa94, 0..9; Freier Kampf Leicht..Max = 0/2/4/7/9, Tabelle
   0x1945578) = Rangstufe - 1: 10 Raenge <-> 10 CPU-Stufen. */
#define NB_RANK_N      40
#define NB_NAME        (g_nb.pick ? nb_pool[g_nb.pick - 1].name : "?") /* nativ: playerSettingParam <code>00 -> c_cha_* */
#define nb_cpu_level(rank) (((rank) - 1) / 4)
#define SCENE_COMMON_BATTLE    0x15c
#define RVA_CAST_CREATE_CHUNK  0x5b98f0
#define RVA_CAST_MOVE          0x5b9c90
#define RVA_CAST_DIR           0x5b9e10
#define RVA_CAST_FOOT_FX       0x5bb4e0
#define RVA_CAST_MOTION        0x5bc070
#define RVA_CAST_RESET_DYN     0x5b9340
#define RVA_CLEAR_STAGE        0x5c4df0
#define RVA_DEMO_INST_FREE     0x608c50
#define RVA_BP_LOOKUP          0x5186c0
#define RVA_BP_TO_PARAM        0x572480
#define RVA_TEAM_SLOT_SET      0x94cde0
#define RVA_SCENE_REQ_CLEAR    0x109da70
#define RVA_SCENE_REQ_ALLOC    0x12725c0
#define RVA_SCENE_REQ_CTOR     0x109ca80
#define RVA_SCENE_REQ_PARAM    0x109d3e0
#define RVA_SCENE_INDEX        0x109f230
#define RVA_SPARAM_CTOR        0x10ae8a0
#define RVA_VT_SCENE_PARAM     0x17742c0
enum { NB_IDLE = 0, NB_ASK, NB_GO };
static int nb_ok(void) {
    static const struct { uint32_t rva; uint8_t b[8]; } F[] = {
        {RVA_CAST_CREATE_CHUNK, {0x48, 0x89, 0x5c, 0x24, 0x08, 0x48, 0x89, 0x74}},
        {RVA_CAST_FOOT_FX, {0x48, 0x89, 0x5c, 0x24, 0x08, 0x57, 0x48, 0x83}},
        {RVA_CAST_RESET_DYN, {0x40, 0x53, 0x48, 0x83, 0xec, 0x20, 0x48, 0x8b}},
        {RVA_CLEAR_STAGE, {0x48, 0x83, 0xec, 0x28, 0xe8, 0x67, 0xb2, 0x04}},
        {RVA_DEMO_INST_FREE, {0x40, 0x53, 0x48, 0x83, 0xec, 0x20, 0x48, 0x8b}},
        {RVA_BP_LOOKUP, {0x40, 0x53, 0x48, 0x83, 0xec, 0x20, 0x48, 0x8b}},
        {RVA_BP_TO_PARAM, {0x48, 0x89, 0x5c, 0x24, 0x08, 0x48, 0x89, 0x6c}},
        {RVA_TEAM_SLOT_SET, {0x48, 0x89, 0x5c, 0x24, 0x08, 0x48, 0x89, 0x74}},
        {RVA_SCENE_REQ_CLEAR, {0x40, 0x53, 0x48, 0x83, 0xec, 0x20, 0x48, 0x8b}},
        {RVA_SCENE_REQ_ALLOC, {0x48, 0x83, 0xec, 0x38, 0x4c, 0x8b, 0xda, 0x48}},
        {RVA_SCENE_REQ_CTOR, {0x40, 0x53, 0x48, 0x83, 0xec, 0x20, 0x48, 0x8b}},
        {RVA_SCENE_REQ_PARAM, {0x48, 0x89, 0x5c, 0x24, 0x08, 0x48, 0x89, 0x6c}},
        {RVA_SCENE_INDEX, {0x4c, 0x8d, 0x41, 0x58, 0xb8, 0x01, 0x00, 0x00}},
        {RVA_SPARAM_CTOR, {0x48, 0x8d, 0x05, 0xb1, 0xa3, 0xac, 0x00, 0xc7}}};
    static int checked, ok;
    if (!checked) {
        checked = 1; ok = 1;
        if (!g_mm_nocheck)
            for (size_t i = 0; i < sizeof F / sizeof F[0]; i++)
                if (memcmp(g_base + F[i].rva, F[i].b, 8)) {
                    ok = 0;
                    mlog("Ninja Battle: Spielfunktion %x passt nicht - kein Herausforderer", F[i].rva);
                }
    }
    return ok;
}
/* v64: bis zu NB_MAX Herausforderer gleichzeitig (Nutzerwunsch nach Test v62/v63: "Maximal 5, sobald einer wegspringt
   kommt der naechste an einen anderen Ort, sie springen immer in der Naehe des Spielers auf die Map aber nicht direkt vor
   einem. Wenn man sie 30 Sekunden nicht anspricht springt er weg und 5 Sekunden spaeter kommt ein neuer").
   Je Platz (g_nbs): FREE (Pause) -> LOAD (Modell + Revolution-Animationen ueber den Ressourcenverwalter, wie v61) -> WAIT
   (Landeplatz suchen: NB_NEAR_MIN..NB_NEAR_MAX vom Spieler, nicht im Blickkegel +-NB_FRONT_ANG, Boden auf Spielerhoehe,
   keine Wand dazwischen, Abstand NB_APART zu den anderen) -> IN (faellt aus NB_JUMP_H mit <code>jmp1) -> LAND (lan0)
   -> STAND (nut0, Leuchten, !-Blase, Namensschild; NB_STAY_S Sekunden ohne Ansprechen) -> OUT (jmp0, springt vom Spieler
   weg nach oben, dann ccDeleteCast) -> GONE (Dateien nach NB_GONE_FR Bildern entladen) -> FREE (NB_GAP_S Sekunden).
   Figuren ohne Sprung-Animationen (Pool-Bit jump) fallen/springen mit nut0. Jede Pool-Figur hoechstens einmal (Cast-Name =
   Kuerzel), nie die eigene Hub-Figur. Neue Hub-Szene (Rueckkehr vom Kampf, Laden <-> Konoha): Stage ist leer -> stehende
   Herausforderer werden an derselben Stelle neu angelegt (BACK), der bekaempfte und alle im Sprung sind weg.
   Angesprochen: Daten des Platzes -> g_nb (Kampf, Kampfvorgaben, Kampf-Anzeige wie bisher), g_nb.slot = Platz. */
#define NB_MAX        2        /* v66 Nutzer: hoechstens 2 */
#define NB_FPS        60
#define NB_STAY_S     30       /* Nutzer: 30 s nicht angesprochen -> springt weg */
#define NB_GAP_S      5        /* Nutzer: 5 s spaeter kommt ein neuer */
#define NB_FIRST_S    2        /* erster Herausforderer nach dem Einblenden, dann je NB_GAP_S der naechste */
#define NB_NEAR_MIN   450.0f
#define NB_NEAR_MAX   1100.0f
#define NB_FRONT_ANG  60.0f    /* nicht direkt vor dem Spieler */
#define NB_APART      350.0f
#define NB_JUMP_H     450.0f   /* cm ueber dem Landeplatz */
#define NB_GRAV       1.2f     /* cm/Bild^2 -> ~27 Bilder Fall */
#define NB_LAND_FR    16
#define NB_OUT_CROUCH 6
#define NB_OUT_FALL   26       /* v68 Test v67: jmp1 (Fall-Pose) erst am hoechsten Punkt, vorher laeuft jmp0 (~20 Bilder) ganz */
#define NB_OUT_FR     40
#define NB_OUT_VZ     22.0f
#define NB_OUT_V      14.0f
#define NB_GONE_FR    30
#define NB_SPOT_TRIES 16
#define RVA_DELETE_CAST 0x5b99d0
#define RVA_DELETE_ANM  0x535540
enum { NBS_FREE = 0, NBS_LOAD, NBS_WAIT, NBS_IN, NBS_LAND, NBS_STAND, NBS_OUT, NBS_GONE, NBS_BACK };
static const char *const NBS_NAMES[] = {"frei", "laedt", "wartet", "springt ein", "landet", "steht", "springt weg", "weg", "neu hinstellen"};
typedef struct {
    int st, t, tries, pick, jump, fought, stay;
    char code[8], file[48], chunk[16], idle[48];
    char path[4][64], jfile[48]; /* v65: jfile = Storm-4-Springen/Landen */
    int npath, waited;
    float cx, cy, cz, cyaw, z, vz, dx, dy;
    int name, rank, kp;
    int eat; /* v68: gegessene Items (Bits in NB_EAT) */
    /* Leuchten + !-Blase (v56) */
    int fx_made, fx_bones, fx_frames, model_logged;
    float icon[3];
    /* Namensschild (v58) */
    int np_state, np_tries, np_frames, np_hidden;
    uint8_t *np_ui;
    float np_half;
} NbSlot;
static NbSlot g_nbs[NB_MAX];
static int g_nbs_init;     /* Startzeiten gesetzt (neuer Hub-Besuch) */
static int g_nb_pause;     /* letztes Bild: Menue/Laden/Ja-Nein offen -> Uhren stehen */
static int g_nb_force = -1; /* nur Offline-Test: feste Pool-Figur */
static int g_nb_max = NB_MAX; /* nur Offline-Test: weniger Plaetze bekommen neue Herausforderer */
static uint64_t g_nb_rng;
static unsigned nb_rand(void) {
    if (!g_nb_rng) g_nb_rng = (uint64_t)fl_qpc() | 1u;
    g_nb_rng ^= g_nb_rng << 13; g_nb_rng ^= g_nb_rng >> 7; g_nb_rng ^= g_nb_rng << 17;
    return (unsigned)(g_nb_rng >> 11);
}
/* v68 Nutzer: "Wenn der Gegner z.b ein Speedbosst bonten gegessen hat hat er ein effekt und das wird angezeigt."
   Herausforderer essen beim Erscheinen 0..2 der Storm-4-Esswaren (Kampf-Items). Wirkung im Kampf ueber den Zustand, den
   Connections-Missionen dem Gegner geben (Tabelle 0x2046ae0, z. B. Eintrag 0 = "Feind-Angriffsstaerke +X %"):
   0x9af060(Zustaende = Figur+0x11758, Zustand, Dauer -1 = ganzer Kampf, Staerke in %). Zustandsnamen 0x2058180. */
#define RVA_COND_ADD   0x9af060
#define RVA_BTL_PLAYER 0xad88b0 /* (Team, Nr. 0..2) -> Figur oder NULL */
#define NB_COND_PCT    20.0f    /* Staerke wie eine Missions-Bedingung "+20 %" */
static const struct { const char *item; int cond; const char *cname; } NB_EAT[] = {
    {"BATTLE_ITEM90", 0x12b, "ATK_UP"},    /* Nahrungspillen: Angriff */
    {"BATTLE_ITEM93", 0x12c, "DEF_UP"},    /* Schildkroetenpillen: Verteidigung */
    {"BATTLE_ITEM126", 0x12d, "SPD_UP"},   /* Schnellrennpille: Bewegungstempo */
    {"BATTLE_ITEM131", 0x12e, "BREAK_UP"}, /* Kraft-Mochi: Abwehrbrecher */
};
#define NB_EAT_N ((int)(sizeof NB_EAT / sizeof NB_EAT[0]))
static int nb_eat_roll(void) {
    unsigned q = nb_rand();
    int n = (int)(q % 3), m = 0; /* 0, 1 oder 2 Items */
    q /= 3;
    while (n > 0) {
        int k = (int)(q % NB_EAT_N);
        q = q / NB_EAT_N + nb_rand();
        if (m & (1 << k)) continue;
        m |= 1 << k; n--;
    }
    return m;
}
/* Zeile fuer die Kampfvorgaben: "1. Name: Beschreibung" (Storm-4-Text ohne "(kurze Dauer)") */
static void nb_eat_line(int k, int num, char *out, size_t cap) {
    int i = inv_find(NB_EAT[k].item);
    char d[160];
    snprintf(d, sizeof d, "%s", i >= 0 ? NH_ITEMS[i].desc : "");
    char *c = strstr(d, " (");
    if (c) *c = 0;
    size_t l = strlen(d);
    while (l && d[l - 1] == '.') d[--l] = 0;
    snprintf(out, cap, "%d. %s: %s", num, i >= 0 ? NH_ITEMS[i].name : NB_EAT[k].item, d);
}
static int nb_eat_list(char *out, size_t cap) {
    int n = 0;
    out[0] = 0;
    for (int k = 0; k < NB_EAT_N; k++)
        if (g_nb.eat & (1 << k)) {
            int i = inv_find(NB_EAT[k].item);
            size_t l = strlen(out);
            snprintf(out + l, cap - l, "%s%s", n ? ", " : "", i >= 0 ? NH_ITEMS[i].name : NB_EAT[k].item);
            n++;
        }
    return n;
}
/* einmal je Kampf, sobald die Gegner-Figuren da sind */
static void nb_eat_apply(void) {
    if (g_nb.eat_done || !g_nb.eat) return;
    int made = 0, seen = 0;
    for (int j = 0; j < 3; j++) {
        uint8_t *pl = ((uint8_t *(*)(int, int))(g_base + RVA_BTL_PLAYER))(1, j);
        void *h = NULL;
        if (!pl || !safe_read(pl + 0x11758, &h, 8) || !h) continue;
        seen++;
        for (int k = 0; k < NB_EAT_N; k++)
            if (g_nb.eat & (1 << k)) {
                ((void (*)(void *, int, int, float))(g_base + RVA_COND_ADD))(h, NB_EAT[k].cond, -1, NB_COND_PCT);
                made++;
            }
    }
    if (!seen) return; /* Figuren noch nicht da: naechstes Bild */
    g_nb.eat_done = 1;
    char l[160];
    nb_eat_list(l, sizeof l);
    mlog("Ninja Battle: Gegner hat gegessen: %s -> %d Zustaende (+%.0f %%) an %d Figur(en)", l, made, NB_COND_PCT, seen);
}
/* Online-Kampfpunkte (KP) je Rang 1..40: ab NB_RANK_KP[r-1] (Connections data/network/NetRankParam.xfbin) */
static const int NB_RANK_KP[NB_RANK_N + 1] = {
    0, 100, 250, 500, 1000, 1250, 1500, 2000, 2500, 3500, 5000, 6500, 8000, 9000, 10000, 11000, 12000, 13000, 14500, 16000,
    17500, 20000, 21000, 22000, 23000, 24000, 25000, 26000, 27000, 28000, 30000, 32000, 34000, 36000, 38000, 40000, 45000,
    50000, 60000, 70000, 99999};
static int nb_rank_of_kp(int kp) {
    int r = 1;
    while (r < NB_RANK_N && kp >= NB_RANK_KP[r]) r++;
    return r;
}
static int nb_kp_in_rank(int rank) {
    int lo = NB_RANK_KP[rank - 1], hi = NB_RANK_KP[rank];
    return lo + (int)(nb_rand() % (unsigned)(hi - lo));
}
static void *nb_cast(const char *name) {
    uint8_t *sm = ((uint8_t *(*)(void))(g_base + RVA_FX_MGR))();
    return sm ? ((void *(*)(void *, const char *))(g_base + RVA_CAST_FIND))(sm, name) : NULL;
}
static int nbs_live(const NbSlot *b) { return b->st >= NBS_IN && b->st <= NBS_OUT; }
static int op_code_used(const char *c); /* v88 */
static int nbs_code_used(const char *c, int self) {
    if (!strcmp(c, g_hub_code) || op_code_used(c)) return 1;
    for (int k = 0; k < NB_MAX; k++)
        if (k != self && g_nbs[k].pick && (g_nbs[k].st != NBS_FREE || g_nbs[k].npath) && !strcmp(g_nbs[k].code, c)) return 1;
    return 0;
}
static void nbs_unload(int s, const char *why) {
    NbSlot *b = &g_nbs[s];
    uint8_t *rm = *(uint8_t **)(g_base + RVA_XF_RESMGR);
    if (b->npath && rm) {
        int fl = xf_flag();
        for (int k = 0; k < b->npath; k++)
            ((void (*)(void *, const char *, int))(g_base + RVA_XF_UNLOAD))(*(void **)(rm + 8), b->path[k], fl);
        mlog("Ninja Battle: Platz %d - %d Dateien von %s entladen (%s)", s + 1, b->npath, b->code, why);
    }
    b->npath = 0;
}
/* Platz wieder frei: naechster nach wait Bildern */
static void nbs_free(int s, int wait, const char *why) {
    nbs_unload(s, why);
    memset(&g_nbs[s], 0, sizeof g_nbs[s]);
    g_nbs[s].t = wait;
}
static int nbs_pick(int s) {
    NbSlot *b = &g_nbs[s];
    int idx[NB_POOL_N], n = 0, i;
    for (i = 0; i < NB_POOL_N; i++)
        if (!nbs_code_used(nb_pool[i].code, s)) idx[n++] = i;
    if (!n) return 0;
    i = g_nb_force >= 0 && g_nb_force < NB_POOL_N && !nbs_code_used(nb_pool[g_nb_force].code, s) ? g_nb_force
                                                                                                  : idx[nb_rand() % (unsigned)n];
    const char *c = nb_pool[i].code;
    b->pick = i + 1;
    b->jump = nb_pool[i].jump;
    snprintf(b->code, sizeof b->code, "%s", c);
    snprintf(b->file, sizeof b->file, "data/spc/%sbod1.xfbin", c);
    snprintf(b->chunk, sizeof b->chunk, "%sbod1", c);
    snprintf(b->idle, sizeof b->idle, "data/rpg/%sbod1r.xfbin", c);
    snprintf(b->jfile, sizeof b->jfile, "data/rpg/%sbod1j.xfbin", c);
    return 1;
}
static int nbs_load(int s) {
    NbSlot *b = &g_nbs[s];
    uint8_t *rm = *(uint8_t **)(g_base + RVA_XF_RESMGR);
    if (!rm) return 0;
    const char *want[4] = {b->file, b->idle, nb_pool[b->pick - 1].extra, NULL}; /* v66: Springen steht mit in idle */
    b->npath = 0;
    for (int k = 0; k < 4; k++) {
        if (!want[k]) continue;
        snprintf(b->path[b->npath], sizeof b->path[0], "%s", want[k]);
        ((void (*)(void *, const char *, int, int))(g_base + RVA_XF_LOAD))(*(void **)(rm + 8), b->path[b->npath], 2, 1);
        b->npath++;
    }
    b->waited = 0;
    mlog("Ninja Battle: Platz %d - %s (%s, Figur %d, Sprung-Animationen %x) - lade %d Dateien", s + 1,
         nb_pool[b->pick - 1].name, b->code, nb_pool[b->pick - 1].id, b->jump, b->npath);
    return 1;
}
static int nbs_loaded(int s) {
    NbSlot *b = &g_nbs[s];
    uint8_t *rm = *(uint8_t **)(g_base + RVA_XF_RESMGR);
    if (!rm) return 0;
    for (int k = 0; k < b->npath; k++)
        if (!((int (*)(void *, const char *))(g_base + RVA_RES_IS_LOADED))(*(void **)(rm + 8), b->path[k])) return 0;
    return 1;
}
static void nbs_motion(int s, const char *suffix, int blend) {
    NbSlot *b = &g_nbs[s];
    char anm[16];
    snprintf(anm, sizeof anm, "%s%s", b->code, suffix);
    ((void (*)(const char *, const char *, const char *, int64_t))(g_base + RVA_CAST_MOTION))(
        b->code, b->idle, anm, blend);
}
#define NBS_HAS(b, bit) (((b)->jump >> (bit)) & 1) /* 0 jmp0, 1 jmp1, 2 lan0 */
static void nbs_move(int s) {
    NbSlot *b = &g_nbs[s];
    ((void (*)(const char *, float, float, float, int, int))(g_base + RVA_CAST_MOVE))(b->code, b->cx, b->cy, b->z, 0, 0);
}
static int nbs_create(int s, const char *suffix) {
    NbSlot *b = &g_nbs[s];
    ((void (*)(const char *, const char *, const char *))(g_base + RVA_CAST_CREATE_CHUNK))(b->code, b->file, b->chunk);
    if (!nb_cast(b->code)) {
        mlog("Ninja Battle: Platz %d - %s nicht angelegt (Versuch %d)", s + 1, b->code, b->tries + 1);
        return 0;
    }
    nbs_move(s);
    ((void (*)(const char *, float, float, float, int, int))(g_base + RVA_CAST_DIR))(b->code, 0, 0, b->cyaw, 0, 0);
    ((void (*)(const char *, int))(g_base + RVA_CAST_FOOT_FX))(b->code, 0);
    nbs_motion(s, suffix, 0);
    ((void (*)(const char *))(g_base + RVA_CAST_RESET_DYN))(b->code);
    return 1;
}
/* Landeplatz nahe beim Spieler, nicht im Blickkegel */
static int nbs_spot(int s, float *ox, float *oy, float *oz) {
    for (int k = 0; k < NB_SPOT_TRIES; k++) {
        float ang = g_fl.yaw + NB_FRONT_ANG + (float)(nb_rand() % (unsigned)(360.0f - 2.0f * NB_FRONT_ANG));
        float d = NB_NEAR_MIN + (float)(nb_rand() % (unsigned)(NB_NEAR_MAX - NB_NEAR_MIN));
        float r = ang * FL_PI / 180.0f, x = g_fl.x + cosf(r) * d, y = g_fl.y + sinf(r) * d, g = 0, nx, ny;
        if (!col_ground(x, y, g_fl.z + 150.0f, &g) || fabsf(g - g_fl.z) > 150.0f) continue;
        if (col_wall(g_fl.x, g_fl.y, g_fl.z, x, y, &nx, &ny)) continue;
        int crowd = 0;
        for (int j = 0; j < NB_MAX; j++) {
            const NbSlot *o = &g_nbs[j];
            if (j == s || !(nbs_live(o) || o->st == NBS_BACK)) continue;
            crowd |= (o->cx - x) * (o->cx - x) + (o->cy - y) * (o->cy - y) < NB_APART * NB_APART;
        }
        if (crowd) continue;
        *ox = x; *oy = y; *oz = g;
        return 1;
    }
    return 0;
}
static void nbs_fx_remove(int s);
static void nbs_np_free(int s);
static void nbs_fx_step(int s);
/* jedes Konoha-Bild (auch beim Einblenden): alle Plaetze weiterschalten */
static void nb_world_step(void) {
    if (g_area != AREA_KONOHA || !nb_ok()) return;
    if (!g_nbs_init) {
        g_nbs_init = 1;
        for (int s = 0; s < NB_MAX; s++)
            if (g_nbs[s].st == NBS_FREE) g_nbs[s].t = (NB_FIRST_S + s * NB_GAP_S) * NB_FPS;
    }
    int hub = nb_cast(g_hub_code) != NULL, calm = g_fl.active && !g_fl.leaving && g_nb.state == NB_IDLE;
    for (int s = 0; s < NB_MAX; s++) {
        NbSlot *b = &g_nbs[s];
        switch (b->st) {
        case NBS_FREE:
            if (!calm || s >= g_nb_max) break;
            if (b->t > 0) { if (!g_nb_pause) b->t--; break; }
            if (!nbs_pick(s) || !nbs_load(s)) { nbs_free(s, NB_GAP_S * NB_FPS, "keine Figur"); break; }
            b->st = NBS_LOAD;
            break;
        case NBS_LOAD:
            if (nbs_loaded(s)) {
                b->st = NBS_WAIT;
                mlog("Ninja Battle: Platz %d - %s geladen nach %d Bildern", s + 1, b->code, b->waited);
            } else if (++b->waited >= NB_LOAD_WAIT) {
                mlog("Ninja Battle: Platz %d - %s nach 20 s nicht geladen", s + 1, b->code);
                nbs_free(s, NB_GAP_S * NB_FPS, "nicht geladen");
            }
            break;
        case NBS_WAIT: {
            float x, y, z;
            if (!hub || !calm || g_nb_pause || !nbs_spot(s, &x, &y, &z)) break;
            b->cx = x; b->cy = y; b->cz = z; b->z = z + NB_JUMP_H; b->vz = 0.0f;
            b->cyaw = atan2f(g_fl.y - y, g_fl.x - x) * 180.0f / FL_PI;
            if (!nbs_create(s, NBS_HAS(b, 1) ? "jmp1" : "nut0")) {
                if (++b->tries >= 3) nbs_free(s, NB_GAP_S * NB_FPS, "nicht angelegt");
                break;
            }
            uint64_t q = nb_rand();
            b->name = (int)(q % NH_NAME_N);
            b->rank = 1 + (int)((q / NH_NAME_N) % NB_RANK_N);
            b->kp = nb_kp_in_rank(b->rank);
            b->eat = nb_eat_roll();
            b->st = NBS_IN; b->t = 0;
            mlog("Ninja Battle: Platz %d - %s (%s) springt ein bei (%.0f, %.0f, %.0f), Spieler bei (%.0f, %.0f) Blick %.0f "
                 "- '%s', Rang %d, %d KP", s + 1, nb_pool[b->pick - 1].name, b->code, x, y, z, g_fl.x, g_fl.y, g_fl.yaw,
                 nh_names[b->name], b->rank, b->kp);
            break;
        }
        case NBS_IN:
            b->vz += NB_GRAV;
            b->z -= b->vz;
            if (b->z <= b->cz) {
                b->z = b->cz;
                b->st = NBS_LAND; b->t = 0;
                if (NBS_HAS(b, 2)) nbs_motion(s, "lan0", 2);
            }
            nbs_move(s);
            break;
        case NBS_LAND:
            if (++b->t >= (NBS_HAS(b, 2) ? NB_LAND_FR : 1)) {
                nbs_motion(s, "nut0", 6);
                b->st = NBS_STAND; b->stay = 0;
            }
            break;
        case NBS_STAND:
            if (!g_nb_pause && g_fl.active && !(g_nb.state != NB_IDLE && g_nb.slot == s)) b->stay++;
            if (b->stay >= NB_STAY_S * NB_FPS && calm) {
                float dx = b->cx - g_fl.x, dy = b->cy - g_fl.y, l = sqrtf(dx * dx + dy * dy);
                if (l < 1.0f) { dx = 1.0f; dy = 0.0f; l = 1.0f; }
                b->dx = dx / l * NB_OUT_V; b->dy = dy / l * NB_OUT_V; b->vz = NB_OUT_VZ;
                nbs_fx_remove(s);
                nbs_np_free(s);
                if (NBS_HAS(b, 0)) nbs_motion(s, "jmp0", 2);
                b->st = NBS_OUT; b->t = 0;
                mlog("Ninja Battle: Platz %d - %s (%s) wurde %d s nicht angesprochen und springt weg", s + 1,
                     nh_names[b->name], b->code, NB_STAY_S);
                break;
            }
            nbs_fx_step(s);
            break;
        case NBS_OUT:
            if (++b->t > NB_OUT_CROUCH) {
                if (b->t == NB_OUT_FALL && NBS_HAS(b, 1)) nbs_motion(s, "jmp1", 6);
                b->cx += b->dx; b->cy += b->dy; b->z += b->vz; b->vz -= NB_GRAV * 0.8f;
                nbs_move(s);
            }
            if (b->t >= NB_OUT_FR) {
                ((void (*)(const char *))(g_base + RVA_DELETE_CAST))(b->code);
                b->st = NBS_GONE; b->t = 0;
            }
            break;
        case NBS_GONE:
            if (++b->t >= NB_GONE_FR) nbs_free(s, NB_GAP_S * NB_FPS, "weggesprungen");
            break;
        case NBS_BACK:
            if (!hub) break;
            b->z = b->cz;
            if (nbs_create(s, "nut0")) {
                b->st = NBS_STAND;
                mlog("Ninja Battle: Platz %d - %s (%s) steht wieder bei (%.0f, %.0f), noch %d s", s + 1, nh_names[b->name],
                     b->code, b->cx, b->cy, (NB_STAY_S * NB_FPS - b->stay) / NB_FPS);
            } else if (++b->tries >= 3) nbs_free(s, NB_GAP_S * NB_FPS, "nicht wieder angelegt");
            break;
        }
    }
}
/* neue Hub-Szene (Stage war leer): Stehende wieder hinstellen, Bekaempfte und Springende sind weg */
static void nbs_scene_reset(void) {
    for (int s = 0; s < NB_MAX; s++) {
        NbSlot *b = &g_nbs[s];
        b->fx_made = 0; b->fx_frames = 0; b->model_logged = 0;
        b->np_state = 0; b->np_ui = NULL; b->np_tries = 0; b->np_frames = 0;
        if (b->st >= NBS_IN && b->st <= NBS_STAND) {
            if (b->fought) { b->st = NBS_GONE; b->t = 0; }
            else if (b->st == NBS_STAND) { b->st = NBS_BACK; b->tries = 0; }
            else { b->st = NBS_GONE; b->t = 0; }
        } else if (b->st == NBS_OUT) { b->st = NBS_GONE; b->t = 0; }
        else if (b->st == NBS_BACK && b->fought) { b->st = NBS_GONE; b->t = 0; }
        if (b->pick) mlog("Ninja Battle: neue Hub-Szene - Platz %d %s: %s", s + 1, b->code, NBS_NAMES[b->st]);
    }
}
/* neuer Hub-Besuch / Hub verlassen: alles entladen, Startzeiten neu */
static void nbs_reset_all(const char *why) {
    for (int s = 0; s < NB_MAX; s++) nbs_unload(s, why);
    memset(g_nbs, 0, sizeof g_nbs);
    g_nbs_init = 0;
}
/* v56: Herausforderer leuchtet und traegt die gruene !-Sprechblase wie Storm-4-Kampf-Bewohner (advSuddenEventParam
   +0x20 = 3 BTL; Wunsch nach Test v55, Farbe "wie Storm-4-Kaempfe": normal violett, schwere Gegner spaeter rot).
   Storm 4: Leuchten 0x4fcf54 waehlt nach mob+0x360 (0 w, 1 b, 2 p, 3 v, 4 r, 5 g) 3efadv_aura_<f>_eff00 und setzt je einen
   Effekt an "l forearm", "r forearm", "l thigh", "r thigh"; Sprechblase = data/ui/max/adv/adv_field.xfbin
   adv_adv_talkicon_subevent00 (adv_icon07 gruenes ! in grauer Blase adv_talkicon_base00, Flaeche 64 x 64 cm, Fuss am
   Ursprung) als 3D-Anm 30 cm ueber dem Kopf, jedes Bild zur Kamera gedreht (inverse Kameradrehung -> Knoten +0x4c,
   +0xa4 = 0). Connections: Balloon-Lua sind Stubs, ccAdvEffectManager gibt es nur im Abenteuer -> Stand-Demo-Anm-
   Objekte wie die Laeufer: ccCreateAnmObject-Kern 0x534b50(Name, Datei, Anm, x, y, z), Ort 0x5359c0, Drehung 0x535a70,
   Suche 0x60ddd0 (Knoten [obj+0x70]). Knochen: Figur [cast+0x70] (ccPlayer; Fach +0xc90 = 0x9cd650 ->
   0x5fcfd0(Modell [+0x208], float[3], Knochen-Endung) = 1 gefunden, Weltort). Ohne Knochen: feste Abstaende NB_FX_FB.
   Stage-Leeren (Kampf, Gebietswechsel, Hub-Ende) raeumt die Objekte mit ab; nach dem Kampf ist Kakashi weg -> keine. */
#define RVA_ANM_CREATE   0x534b50
#define RVA_BONE_POS     0x9cd650
#define NB_FX_AURA_FILE  "data/effect/3efadv.xfbin"
#define NB_FX_AURA_ANM   "3efadv_aura_v_eff00"   /* violett = normaler Gegner (Storm 4 BTL); schwer: 3efadv_aura_r_eff00 */
#define NB_FX_ICON_FILE  "data/ui/adv/adv_free_r00.xfbin"   /* v65 (Nutzer): Revolution-Blase mit zwei Figuren */
#define NB_FX_ICON_ANM   "adv_adv_talkicon_buddy00"
#define NB_FX_ICON_UP    25.0f                   /* Storm 4: Kopf + 30; v58 + 55 war "viel zu hoch" (Test v58) */
#define NB_FX_HEAD_FB    185.0f                  /* Kopfhoehe ohne Knochen (v57: 170 -> Blase hing im Kopf, Test v56) */
static const char *const NB_FX_BONE[4] = {"l forearm", "r forearm", "l thigh", "r thigh"};
static const float NB_FX_FB[4][3] = {{24, 6, 105}, {-24, 6, 105}, {11, 0, 72}, {-11, 0, 72}}; /* links, vor, hoch */
static int nb_fx_ok(void) {
    static int checked, ok;
    if (!checked) {
        static const struct { uint32_t rva; uint8_t b[8]; } F[] = {
            {RVA_ANM_CREATE, {0x48, 0x89, 0x6c, 0x24, 0x10, 0x48, 0x89, 0x74}},
            {RVA_BONE_POS, {0x48, 0x8b, 0x89, 0x08, 0x02, 0x00, 0x00, 0x48}},
            {RVA_ANM_POS, {0x40, 0x53, 0x48, 0x83, 0xec, 0x60, 0x0f, 0x29}},
            {RVA_ANM_ROT, {0x48, 0x8b, 0xc4, 0x53, 0x48, 0x81, 0xec, 0x20}},
            {RVA_ANM_FIND, {0x40, 0x53, 0x48, 0x83, 0xec, 0x20, 0x48, 0x8b}}};
        checked = 1; ok = 1;
        if (!g_mm_nocheck)
            for (size_t i = 0; i < sizeof F / sizeof F[0]; i++)
                if (memcmp(g_base + F[i].rva, F[i].b, F[i].rva == RVA_ANM_POS ? 6 : 8)) {
                    ok = 0;
                    mlog("Ninja Battle: Spielfunktion %x passt nicht - kein Leuchten/!-Zeichen", F[i].rva);
                }
    }
    return ok;
}
/* Figur des Herausforderers mit GetBonePos (sonst NULL -> feste Abstaende) */
static uint8_t *nb_fx_model(int s) {
    NbSlot *b = &g_nbs[s];
    uint8_t *cast = nb_cast(b->code), *m = NULL, *vt = NULL, *fn = NULL;
    int ok = cast && safe_read(cast + 0x70, &m, 8) && m && safe_read(m, &vt, 8) && vt &&
             safe_read(vt + 0xc90, &fn, 8) && fn == g_base + RVA_BONE_POS;
    if (!b->model_logged) {
        b->model_logged = 1;
        mlog("Ninja Battle: Platz %d - Figur fuer Knochen %p (Fach +0xc90 %p) - %s", s + 1, m, fn,
             ok ? "GetBonePos" : "keine ccPlayer-Figur, feste Abstaende");
    }
    return ok ? m : NULL;
}
static int nb_fx_bone(int s, uint8_t *m, const char *bone, float out[3]) {
    const NbSlot *b = &g_nbs[s];
    float p[3] = {0, 0, 0};
    if (!m || ((int (*)(void *, float *, const char *))(g_base + RVA_BONE_POS))(m, p, bone) != 1) return 0;
    float dx = p[0] - b->cx, dy = p[1] - b->cy, dz = p[2] - b->cz;
    if (dx * dx + dy * dy > 150.0f * 150.0f || dz < -30.0f || dz > 260.0f) return 0; /* Knochen noch nicht gestellt */
    out[0] = p[0]; out[1] = p[1]; out[2] = p[2];
    return 1;
}
/* v64: Effekt-Namen je Platz (nh_nb<Platz>_aura<0..3>, nh_nb<Platz>_icon) */
static void nb_fx_name(int s, int i, char *out, size_t n) {
    if (i < 4) snprintf(out, n, "nh_nb%d_aura%d", s, i);
    else snprintf(out, n, "nh_nb%d_icon", s);
}
/* Sprechblase zur Kamera: lokal Y -> oben, lokal Z (Flaechennormale) -> zur Kamera.
   v59 (Test v58: von vorne richtig, von hinten kopfueber und zu tief, von der Seite nur ein Strich): die Blase drehte sich
   nur in ihrer eigenen Ebene (wie ein Uhrzeiger um den Fuss), die Flaeche zeigte immer gleich. Das Spiel nimmt fuer die
   Darstellung die Winkel (0x535a70 speichert sie bei +0x570 und baut M = Rz * Ry * Rx, Zeilenvektoren, jede Drehung
   im Uhrzeigersinn um ihre Achse); die von v57 nach +0x4c geschriebene Matrix wirkt nicht (Log "gehalten" sagte nichts,
   bei Kamera 90 sind beide gleich). rz kommt zuerst = Drehung in der Blasenebene -> falsch. Richtig: ry zuerst (um die
   Hochachse der Blase), dann rx -90 (aufstellen): Normale = (-sin ry, -cos ry, 0) = Richtung zur Kamera (-cos k, -sin k)
   -> ry = 90 - Kamerablick. */
static void nb_fx_billboard(int s) {
    char name[24];
    nb_fx_name(s, 4, name, sizeof name);
    ((void (*)(const char *, float, float, float))(g_base + RVA_ANM_ROT))(name, -90.0f, 90.0f - g_fl.cam_yaw, 0.0f);
}
/* stehender Herausforderer: Effekte anlegen (einmal) und an die Knochen setzen */
static void nbs_fx_step(int s) {
    NbSlot *b = &g_nbs[s];
    if (!nb_fx_ok()) return;
    uint8_t *m = nb_fx_model(s);
    float r = b->cyaw * FL_PI / 180.0f, c = cosf(r), sn = sinf(r), p[5][3];
    int bones = 0;
    for (int i = 0; i < 4; i++) {
        if (nb_fx_bone(s, m, NB_FX_BONE[i], p[i])) { bones++; continue; }
        float side = NB_FX_FB[i][0], fw = NB_FX_FB[i][1];
        p[i][0] = b->cx + c * fw - sn * side;
        p[i][1] = b->cy + sn * fw + c * side;
        p[i][2] = b->cz + NB_FX_FB[i][2];
    }
    if (nb_fx_bone(s, m, "head", p[4])) bones++;
    else { p[4][0] = b->cx; p[4][1] = b->cy; p[4][2] = b->cz + NB_FX_HEAD_FB; }
    p[4][2] += NB_FX_ICON_UP;
    memcpy(b->icon, p[4], sizeof b->icon); /* v58 */
    typedef void (*CreateFn)(const char *, const char *, const char *, float, float, float);
    typedef void (*PosFn)(const char *, float, float, float);
    for (int i = 0; i < 5; i++) {
        char name[24];
        nb_fx_name(s, i, name, sizeof name);
        if (!b->fx_made)
            ((CreateFn)(g_base + RVA_ANM_CREATE))(name, i < 4 ? NB_FX_AURA_FILE : NB_FX_ICON_FILE,
                                                  i < 4 ? NB_FX_AURA_ANM : NB_FX_ICON_ANM, p[i][0], p[i][1], p[i][2]);
        else
            ((PosFn)(g_base + RVA_ANM_POS))(name, p[i][0], p[i][1], p[i][2]);
    }
    b->fx_frames++;
    if (!b->fx_made || (bones != b->fx_bones && b->fx_frames < 600) || b->fx_frames == 30)
        mlog("Ninja Battle: Platz %d - %s %s + %s (Bild %d), Knochen %d/5, Zeichen %+.0f cm ueber dem Boden", s + 1,
             b->fx_made ? "Leuchten" : "angelegt: Leuchten", NB_FX_AURA_ANM, NB_FX_ICON_ANM, b->fx_frames, bones,
             p[4][2] - b->cz);
    b->fx_made = 1;
    b->fx_bones = bones;
    nb_fx_billboard(s);
}
static void nbs_fx_remove(int s) {
    NbSlot *b = &g_nbs[s];
    if (!b->fx_made) return;
    for (int i = 0; i < 5; i++) {
        char name[24];
        nb_fx_name(s, i, name, sizeof name);
        ((void (*)(const char *))(g_base + RVA_DELETE_ANM))(name);
    }
    b->fx_made = 0;
}
/* v82 (Nutzer: "beim Sprinten mit Chakra im Hub ein Chakra-Effekt bis man aufhoert"; Wahl: Chakra-Sprint-Aura aus dem
   Kampf): Connections spielt beim Chakra-Sprint effectprm 0xf5 = 1efc_charge_dash01 (data/effect/1efcmn.xfbin, Anm mit
   Schleife +0xa = 1) am Knochen "spine" (0x23a09d; Start-Stoss 0x1a2 charge_dash00 ohne Schleife am Boden "trall").
   1efcmn laedt das Hub-Skript ohnehin. Hub: Anm-Objekt anlegen, jedes Bild an die Figur (Wirbelsaeule, sonst +100 cm)
   und in Laufrichtung drehen, beim Ende des Sprints loeschen. Neue Szene leert die Stage -> nur Merker zuruecksetzen. */
/* v83 (Test v82: "sitzt an der Figur, aber zu viel des Guten - nur ein leichter blauer Effekt"; Wahl: ruhige Chakra-Aura):
   1efc_chakra01lb (gleiche Datei, Schleife 80 Bilder, 6 Teile, ohne Blitze/Funkenregen) an den Fuessen. */
#define FL_AURA_NAME "nh_sprint_aura"
#define FL_AURA_FILE "data/effect/1efcmn.xfbin"
#define FL_AURA_ANM  "1efc_chakra01lb"
#define FL_AURA_UP   100.0f
#define FL_AURA_LIFT 50.0f
static struct { int made, logged; } g_aura;
static void fl_aura(int on) {
    if (!on) {
        if (g_aura.made) {
            ((void (*)(const char *))(g_base + RVA_DELETE_ANM))(FL_AURA_NAME);
            g_aura.made = 0;
        }
        return;
    }
    if (!nb_fx_ok()) return;
    float p[3] = {g_fl.x, g_fl.y, g_fl.z + FL_AURA_LIFT}; /* v83: Fuesse; v84 (Test v83: "die Haelfte ist im Boden"): hoeher */
    int bone = 0;
    (void)FL_AURA_UP;
    if (!g_aura.made) {
        ((void (*)(const char *, const char *, const char *, float, float, float))(g_base + RVA_ANM_CREATE))(
            FL_AURA_NAME, FL_AURA_FILE, FL_AURA_ANM, p[0], p[1], p[2]);
        g_aura.made = 1;
        if (g_aura.logged++ < 6) mlog("Sprint: Chakra-Aura %s an (%.0f, %.0f, %.0f) %s", FL_AURA_ANM, p[0], p[1], p[2],
                                      bone ? "(Knochen)" : "(an den Fuessen)");
    } else
        ((void (*)(const char *, float, float, float))(g_base + RVA_ANM_POS))(FL_AURA_NAME, p[0], p[1], p[2]);
    ((void (*)(const char *, float, float, float))(g_base + RVA_ANM_ROT))(FL_AURA_NAME, 0.0f, 0.0f, g_fl.yaw + 90.0f);
}
/* v85 (Test v84: "bei der Gegnersuche soll mein Charakter genau so leuchten wie die NPCs, solange er in der Pose ist"):
   gleiche Storm-4-Aura wie die Herausforderer (NB_FX_AURA_ANM an Unterarmen + Oberschenkeln, ohne Knochen feste
   Abstaende NB_FX_FB in Blickrichtung). 3efadv laedt nur die Konoha-Szene -> im Laden kein Leuchten. */
static struct { int made, logged, bones; } g_pglow;
static void pose_glow(int on) {
    char name[24];
    if (!on || g_area != AREA_KONOHA) {
        if (g_pglow.made) {
            for (int i = 0; i < 4; i++) {
                snprintf(name, sizeof name, "nh_pose_aura%d", i);
                ((void (*)(const char *))(g_base + RVA_DELETE_ANM))(name);
            }
            g_pglow.made = 0;
            if (g_pglow.logged++ < 20) mlog("Siegerpose: Leuchten aus");
        }
        return;
    }
    if (!nb_fx_ok()) return;
    uint8_t *cast = nb_cast(g_hub_code), *m = NULL, *vt = NULL, *fn = NULL;
    int bp = cast && safe_read(cast + 0x70, &m, 8) && m && safe_read(m, &vt, 8) && vt && safe_read(vt + 0xc90, &fn, 8) &&
             fn == g_base + RVA_BONE_POS;
    float r = g_fl.yaw * FL_PI / 180.0f, c = cosf(r), sn = sinf(r), p[4][3];
    int bones = 0;
    for (int i = 0; i < 4; i++) {
        float q[3] = {0, 0, 0};
        if (bp && ((int (*)(void *, float *, const char *))(g_base + RVA_BONE_POS))(m, q, NB_FX_BONE[i]) == 1) {
            float dx = q[0] - g_fl.x, dy = q[1] - g_fl.y, dz = q[2] - g_fl.z;
            if (dx * dx + dy * dy < 150.0f * 150.0f && dz > -30.0f && dz < 260.0f) { memcpy(p[i], q, sizeof q); bones++; continue; }
        }
        float side = NB_FX_FB[i][0], fw = NB_FX_FB[i][1];
        p[i][0] = g_fl.x + c * fw - sn * side;
        p[i][1] = g_fl.y + sn * fw + c * side;
        p[i][2] = g_fl.z + NB_FX_FB[i][2];
    }
    for (int i = 0; i < 4; i++) {
        snprintf(name, sizeof name, "nh_pose_aura%d", i);
        if (!g_pglow.made)
            ((void (*)(const char *, const char *, const char *, float, float, float))(g_base + RVA_ANM_CREATE))(
                name, NB_FX_AURA_FILE, NB_FX_AURA_ANM, p[i][0], p[i][1], p[i][2]);
        else
            ((void (*)(const char *, float, float, float))(g_base + RVA_ANM_POS))(name, p[i][0], p[i][1], p[i][2]);
    }
    if ((!g_pglow.made || bones != g_pglow.bones) && g_pglow.logged++ < 20)
        mlog("Siegerpose: Leuchten %s %s, Knochen %d/4", g_pglow.made ? "weiter" : "an", NB_FX_AURA_ANM, bones);
    g_pglow.made = 1;
    g_pglow.bones = bones;
}
/* v58: Namensschild unter der !-Blase (Wunsch nach Test v56: "unter dem Symbol der Spielername wie auf Bild 2" - Storm
   Revolution, Doppelgaenger-Schild; Namen: 200 ausgedachte Gamer-Tags, tools/gen_player_names.py). Revolution zeichnete
   den Text selbst ueber der Textur adv_free_clone_id_base00 -> eigene Einblendung nh_namepl.gfx (Connections-Untertitel
   mit Revolution-Bild, build_namepl_gfx.py): _root.all_nut.subtitle.SetName(Name) und Set3Line(x, y, halbe Breite)
   (Bildschirm 1920 x 1080, Rueckgabe = Textfeldbreite). Jedes Bild: Blasen-Fuss mit der zuletzt gesetzten Kamera
   (FL_CAM_FOV waagerecht) auf den Bildschirm projizieren, Schild NP_GAP Pixel darunter. Ausgeblendet (aus dem Bild
   geschoben) bei offenem Menue, beim Verlassen, hinter der Kamera oder weiter als NP_FAR.
   v59 (Test v58: "Set3Line antwortet nicht" nach 5 s): Bereitschaft am Rueckgabewert erkannt - der kam nie (v58-Set3Line
   gab GetTextFieldWidth zurueck, das vor SetText wohl scheitert). Jetzt wie die Lebensanzeige: Film-Knoten + Objekt
   NP_OBJ vorhanden (0xea5d40), dann SetName; Set3Line gibt true zurueck. */
#define NP_GAP     28.0f     /* Pixel unter dem Blasen-Fuss bis zur Schild-Mitte (Schild 48 hoch) */
#define NP_CHAR_W  15.5f     /* geschaetzte Zeichenbreite bei Groesse 30 (Pixel) */
#define NP_PAD     10.0f
#define NP_FAR     3000.0f   /* cm */
#define NP_OFF     -4000.0
#define NP_NEAR    500.0f    /* v67 Nutzer: Namen werden mit der Entfernung kleiner - bis hier volle Groesse */
#define NP_MIN_SC  0.4f      /* kleinste Groesse */
/* v64: je stehendem Herausforderer ein eigenes Schild; v66: eigene Datei je Platz (gleicher Pfad = nur ein Film, Test v65) */
static const char *const NP_PATHS[NB_MAX] = {NP_PATH, NP_PATH2};
static void nbs_np_free(int s) {
    NbSlot *b = &g_nbs[s];
    if (b->np_ui) {
        ((void (*)(void *, const char *))(g_base + 0x72bb50))(b->np_ui, NP_PATHS[s]);
        void (**vt)(void *, int) = *(void (***)(void *, int))b->np_ui;
        vt[0](b->np_ui, 1);
        mlog("Namensschild: Platz %d entfernt", s + 1);
    }
    b->np_ui = NULL; b->np_state = 0; b->np_tries = 0; b->np_frames = 0; b->np_hidden = 0;
}
/* v83: Schild "Suche Gegner" ueber der Figur waehrend der Siegerpose (gleiche Einblendung wie die Herausforderer,
   eigene Datei nh_namepl3). Weich ein (SP_IN s) und aus (SP_OUT s) ueber die Flash-Eigenschaft alpha; bei 0 aus dem Bild. */
#define SP_TEXT "Suche Gegner"
#define SP_IN   0.25
#define SP_OUT  0.5
#define SP_HEAD 175.0f   /* cm ueber den Fuessen, wenn kein Kopf-Knochen */
#define SP_GAP  34.0f    /* Pixel ueber dem Kopf bis zur Schild-Mitte */
#define SP_LOW    0.15f  /* v84: Puls-Tiefe */
#define SP_PERIOD 1.6f   /* v84: Sekunden je Puls */
static struct { uint8_t *ui; int state, tries, want, logged, frames; float alpha, half, pulse; int64_t t; } g_sp;
static void sp_free(void) {
    if (g_sp.ui) {
        ((void (*)(void *, const char *))(g_base + 0x72bb50))(g_sp.ui, NP_PATH3);
        void (**vt)(void *, int) = *(void (***)(void *, int))g_sp.ui;
        vt[0](g_sp.ui, 1);
        mlog("Suche Gegner: Schild entfernt");
    }
    g_sp.ui = NULL; g_sp.state = 0; g_sp.tries = 0; g_sp.alpha = 0; g_sp.want = 0; g_sp.t = 0;
}
static void sp_show(int on) {
    g_sp.want = on;
    if (on && g_sp.state == 9) g_sp.state = 0; /* neuer Versuch */
}
static void op_np_free_all(void);
static void np_free(void) {
    for (int s = 0; s < NB_MAX; s++) nbs_np_free(s);
    sp_free(); /* v83 */
    op_np_free_all(); /* v88 */
}
static int np_call(int s, const char *fn, GfxVal *a, int n, double *ret) {
    GfxVal r;
    gv(&r, 0);
    ((void (*)(void *, const char *, const char *, const char *, void *, void *, int))(g_base + 0x72c5d0))(
        g_nbs[s].np_ui, NP_PATHS[s], NP_OBJ, fn, &r, a, n);
    int t = r.type & 0x8f, ok = t >= 2 && t <= 6;
    if (ret) *ret = t == 5 ? r.v.d : (t == 3 || t == 4) ? (double)(int32_t)r.v.i : t == 2 ? (double)(r.v.i & 0xff) : -1.0;
    gv_free(&r);
    return ok;
}
/* Weltort -> Bildschirm 1920 x 1080 (0 = hinter der Kamera / keine Kamera) */
static int np_project(const float p[3], float *sx, float *sy) {
    if (!g_fl.cam_set) return 0;
    float f[3] = {g_fl.tgt[0] - g_fl.eye[0], g_fl.tgt[1] - g_fl.eye[1], g_fl.tgt[2] - g_fl.eye[2]};
    float fl = sqrtf(f[0] * f[0] + f[1] * f[1] + f[2] * f[2]);
    if (fl < 1e-3f) return 0;
    for (int i = 0; i < 3; i++) f[i] /= fl;
    float rl = sqrtf(f[0] * f[0] + f[1] * f[1]);
    if (rl < 1e-3f) return 0;
    float r[3] = {f[1] / rl, -f[0] / rl, 0.0f}; /* rechts = Blick x oben (Stick rechts = (sin, -cos)) */
    float u[3] = {r[1] * f[2] - r[2] * f[1], r[2] * f[0] - r[0] * f[2], r[0] * f[1] - r[1] * f[0]};
    float d[3] = {p[0] - g_fl.eye[0], p[1] - g_fl.eye[1], p[2] - g_fl.eye[2]};
    float zc = d[0] * f[0] + d[1] * f[1] + d[2] * f[2];
    if (zc < 30.0f) return 0;
    float sc = 960.0f / tanf(FL_CAM_FOV * 0.5f * FL_PI / 180.0f);
    *sx = 960.0f + (d[0] * r[0] + d[1] * r[1] + d[2] * r[2]) / zc * sc;
    *sy = 540.0f - (d[0] * u[0] + d[1] * u[1] + d[2] * u[2]) / zc * sc;
    return 1;
}
static void nbs_np_step(int s, int menu) {
    NbSlot *b = &g_nbs[s];
    if (b->np_state == 9) return;
    if (b->st != NBS_STAND || g_area != AREA_KONOHA || !b->fx_made) {
        if (b->np_ui) nbs_np_free(s);
        return;
    }
    GfxVal a[4];
    if (!b->np_state) {
        if (!((int (*)(void *, const char *))(g_base + 0xc0f9a0))(g_mm.loader, NP_PATHS[s])) {
            if (++b->np_tries == 600) mlog("Namensschild: %s nach 10 s noch nicht geladen", NP_PATHS[s]);
            return;
        }
        uint8_t *ui = ((uint8_t *(*)(size_t, const char *, int))(g_base + RVA_GAME_ALLOC))(0x60, "ninjaheroes.c", __LINE__);
        if (!ui) { b->np_state = 9; return; }
        memset(ui, 0, 0x60);
        ((void (*)(void *))(g_base + 0x72b060))(ui);
        void *h = NULL;
        ((void *(*)(void *, void **, const char *, int, int, int))(g_base + 0x72b870))(ui, &h, NP_PATHS[s], 1, 4, 0);
        if (h) ((void (*)(void *))(g_base + 0xea5e70))(h);
        b->np_ui = ui; b->np_state = 1; b->np_tries = 0;
        b->np_half = (float)strlen(nh_names[b->name]) * NP_CHAR_W * 0.5f + NP_PAD;
        mlog("Namensschild: Platz %d Film angelegt (UI %p, Film %p), Name Nr. %d '%s'", s + 1, ui, h, b->name + 1,
             nh_names[b->name]);
        return;
    }
    float sx = 0, sy = 0;
    float dx = b->icon[0] - g_fl.tgt[0], dy = b->icon[1] - g_fl.tgt[1];
    int show = !menu && !g_fl.leaving && dx * dx + dy * dy < NP_FAR * NP_FAR && np_project(b->icon, &sx, &sy);
    float dist = sqrtf(dx * dx + dy * dy), sc = dist > NP_NEAR ? NP_NEAR / dist : 1.0f;
    if (sc < NP_MIN_SC) sc = NP_MIN_SC;
    double x = show ? sx : NP_OFF, y = show ? sy + NP_GAP * sc : NP_OFF, ret = -1.0;
    if (b->np_state == 1) {
        void *film = ui_movie(b->np_ui, NP_PATHS[s]);
        int ready = 0;
        ++b->np_tries;
        if (film && b->np_tries >= 2) {
            GfxVal c;
            gv(&c, 0);
            ((void (*)(void *, GfxVal *, const char *))(g_base + 0xea5d40))(film, &c, NP_OBJ);
            ready = gv_isobj(&c);
            gv_free(&c);
        }
        if (!ready) {
            if (b->np_tries >= 300) {
                mlog("Namensschild: Platz %d - %s nach 5 s nicht da (Film-Knoten %p) - Schild aus", s + 1, NP_OBJ, film);
                nbs_np_free(s); b->np_state = 9;
            }
            return;
        }
        gv_str(&a[0], nh_names[b->name]);
        np_call(s, "SetName", a, 1, NULL);
        b->np_state = 2;
        mlog("Namensschild: Platz %d bereit nach %d Bildern, SetName('%s')", s + 1, b->np_tries, nh_names[b->name]);
    }
    gv_num(&a[0], x); gv_num(&a[1], y); gv_num(&a[2], b->np_half); gv_num(&a[3], sc);
    np_call(s, "Set3Line", a, 4, &ret);
    if (++b->np_frames == 1 || b->np_frames == 60 || show != !b->np_hidden)
        if (b->np_frames <= 600)
            mlog("Namensschild: Platz %d Bild %d %s bei (%.0f, %.0f), halbe Breite %.0f, Groesse %.2f (%.0f cm), Set3Line %s", s + 1,
                 b->np_frames, show ? "sichtbar" : "ausgeblendet", x, y, b->np_half, sc, dist, ret > 0.5 ? "ok" : "OHNE ANTWORT");
    b->np_hidden = !show;
}
static int sp_call(const char *fn, GfxVal *a, int n, double *ret) {
    GfxVal r;
    gv(&r, 0);
    ((void (*)(void *, const char *, const char *, const char *, void *, void *, int))(g_base + 0x72c5d0))(
        g_sp.ui, NP_PATH3, NP_OBJ, fn, &r, a, n);
    int t = r.type & 0x8f, ok = t >= 2 && t <= 6;
    if (ret) *ret = t == 5 ? r.v.d : (t == 3 || t == 4) ? (double)(int32_t)r.v.i : t == 2 ? (double)(r.v.i & 0xff) : -1.0;
    gv_free(&r);
    return ok;
}
static void sp_step(int menu) {
    if (g_sp.state == 9) return;
    int64_t now = fl_qpc();
    float dt = g_sp.t ? (float)((double)(now - g_sp.t) / fl_qpf()) : 0.0f;
    g_sp.t = now;
    if (dt < 0.0f) dt = 0.0f;
    if (dt > 0.1f) dt = 0.1f;
    int want = g_sp.want && !menu && !g_fl.leaving;
    if (!g_sp.ui) {
        if (!want) return;
        if (!((int (*)(void *, const char *))(g_base + 0xc0f9a0))(g_mm.loader, NP_PATH3)) {
            if (++g_sp.tries == 600) mlog("Suche Gegner: %s nach 10 s noch nicht geladen", NP_PATH3);
            return;
        }
        uint8_t *ui = ((uint8_t *(*)(size_t, const char *, int))(g_base + RVA_GAME_ALLOC))(0x60, "ninjaheroes.c", __LINE__);
        if (!ui) { g_sp.state = 9; return; }
        memset(ui, 0, 0x60);
        ((void (*)(void *))(g_base + 0x72b060))(ui);
        void *h = NULL;
        ((void *(*)(void *, void **, const char *, int, int, int))(g_base + 0x72b870))(ui, &h, NP_PATH3, 1, 4, 0);
        if (h) ((void (*)(void *))(g_base + 0xea5e70))(h);
        g_sp.ui = ui; g_sp.state = 1; g_sp.tries = 0; g_sp.alpha = 0;
        g_sp.half = (float)strlen(SP_TEXT) * NP_CHAR_W * 0.5f + NP_PAD;
        mlog("Suche Gegner: Schild angelegt (UI %p, Film %p)", ui, h);
        return;
    }
    GfxVal a[4];
    if (g_sp.state == 1) {
        void *film = ui_movie(g_sp.ui, NP_PATH3);
        int ready = 0;
        ++g_sp.tries;
        if (film && g_sp.tries >= 2) {
            GfxVal c;
            gv(&c, 0);
            ((void (*)(void *, GfxVal *, const char *))(g_base + 0xea5d40))(film, &c, NP_OBJ);
            ready = gv_isobj(&c);
            gv_free(&c);
        }
        if (!ready) {
            if (g_sp.tries >= 300) { mlog("Suche Gegner: %s nach 5 s nicht da - Schild aus", NP_OBJ); sp_free(); g_sp.state = 9; }
            return;
        }
        gv_str(&a[0], SP_TEXT);
        sp_call("SetName", a, 1, NULL);
        g_sp.state = 2; g_sp.frames = 0;
        mlog("Suche Gegner: Schild bereit nach %d Bildern", g_sp.tries);
    }
    /* weich ein/aus */
    float pa = g_sp.alpha;
    /* v84 (Test v83: "Suche Gegner soll ein- und ausblenden"): waehrend der Suche weich pulsieren SP_LOW..1 */
    if (want) {
        if (g_sp.pulse <= 0.0f) {
            g_sp.alpha += dt / (float)SP_IN;
            if (g_sp.alpha >= 1.0f) { g_sp.alpha = 1.0f; g_sp.pulse = 0.001f; }
        } else {
            g_sp.pulse += dt;
            g_sp.alpha = SP_LOW + (1.0f - SP_LOW) * 0.5f * (1.0f + cosf(2.0f * FL_PI * g_sp.pulse / SP_PERIOD));
        }
    } else {
        g_sp.pulse = 0.0f;
        g_sp.alpha -= dt / (float)SP_OUT; if (g_sp.alpha < 0.0f) g_sp.alpha = 0.0f;
    }
    if (pa <= 0.0f && g_sp.alpha <= 0.0f && g_sp.frames > 0) return; /* unsichtbar, schon aus dem Bild */
    /* Kopf der Figur (Knochen "head", sonst SP_HEAD ueber den Fuessen) */
    float p[3] = {g_fl.x, g_fl.y, g_fl.z + SP_HEAD};
    int bone = 0;
    uint8_t *cast = nb_cast(g_hub_code), *m = NULL, *vt = NULL, *fn = NULL;
    if (cast && safe_read(cast + 0x70, &m, 8) && m && safe_read(m, &vt, 8) && vt && safe_read(vt + 0xc90, &fn, 8) &&
        fn == g_base + RVA_BONE_POS) {
        float q[3] = {0, 0, 0};
        if (((int (*)(void *, float *, const char *))(g_base + RVA_BONE_POS))(m, q, "head") == 1) {
            float dx = q[0] - g_fl.x, dy = q[1] - g_fl.y, dz = q[2] - g_fl.z;
            if (dx * dx + dy * dy < 150.0f * 150.0f && dz > 60.0f && dz < 260.0f) { memcpy(p, q, sizeof p); p[2] += 20.0f; bone = 1; }
        }
    }
    float sx = 0, sy = 0;
    int show = g_sp.alpha > 0.0f && np_project(p, &sx, &sy);
    double x = show ? sx : NP_OFF, y = show ? sy - SP_GAP : NP_OFF, ret = -1.0;
    gv_num(&a[0], x); gv_num(&a[1], y); gv_num(&a[2], g_sp.half); gv_num(&a[3], 1.0);
    sp_call("Set3Line", a, 4, &ret);
    GfxVal v;
    gv_num(&v, g_sp.alpha);
    ((void (*)(void *, const char *, const char *, const char *, void *))(g_base + RVA_UI_SET))(g_sp.ui, NP_PATH3, NP_OBJ, "alpha", &v);
    if ((++g_sp.frames == 1 || (pa < 1.0f && g_sp.alpha >= 1.0f && g_sp.pulse < 0.01f) || (pa > 0.0f && g_sp.alpha <= 0.0f)) &&
        g_sp.logged < 30) {
        g_sp.logged++;
        mlog("Suche Gegner: %s bei (%.0f, %.0f), Deckkraft %.2f, %s, Set3Line %s", show ? "sichtbar" : "aus dem Bild", x, y,
             g_sp.alpha, bone ? "Kopf-Knochen" : "ohne Knochen", ret > 0.5 ? "ok" : "OHNE ANTWORT");
    }
}
#include "nh_online.h" /* v88: Online-Hub (Steam-Lobby, andere Spieler im Hub) */
static void np_step(int menu) {
    if (!g_mm.ok || !g_mm.loader) return;
    for (int s = 0; s < NB_MAX; s++) nbs_np_step(s, menu);
    sp_step(menu); /* v83 */
    op_np_step(menu); /* v88 */
}
/* Spieler laeuft nicht durch einen Herausforderer: Schritt naeher heran als NB_BODY_R wird verworfen */
/* v85 (Test v84: "an meiner letzten Position im Hub soll ein NPC stehen, den man ansprechen kann; er fragt 'Moechtest du
   reisen?'"; Wahl: Konoha-Wache, erstmal nur die Frage): letzte Stelle laut Log v84 (-4, -833, 11). Aussehen = stehender
   Storm-4-Konoha-Chunin nh_mob_033 (Look dkcn01, Modell ktnn01bod1, Stehen xmennut14) aus data/rpg/nh_mob_konoha.xfbin
   (das Hub-Skript legt ihn in Gebiet 3 an; zweites Anm-Objekt mit derselben Anm). Darueber die Revolution-Sprechblase wie
   bei den Herausforderern. A in der Naehe -> einander zuwenden -> Ja/Nein "Moechtest du reisen?" -> Ja: Sprechfenster
   (Konoha-Wache) "Reisen ist bald moeglich ..." -> A schliesst. Spieler laeuft nicht durch die Wache. */
#define TV_X      (-4.0f)
#define TV_Y      (-833.0f)
#define TV_Z      11.0f
#define TV_YAW    90.0f          /* schaut nach +y (zum Startplatz) */
#define TV_OBJ    "nh_travel"
#define TV_ICON   "nh_travel_icon"
#define TV_ANM    "nh_mob_033"
#define TV_TALK_R 220.0f
#define TV_HEAD   185.0f
enum { TV_IDLE = 0, TV_ASK, TV_CAP };
static struct { int made, state, prev_a, logged; float yaw; uint8_t *dlg; } g_tv;
static void tv_place(void) {
    typedef void (*RotFn)(const char *, float, float, float);
    if (!g_tv.made) {
        typedef void (*CreateFn)(const char *, const char *, const char *, float, float, float);
        ((CreateFn)(g_base + RVA_ANM_CREATE))(TV_OBJ, WK_FILE, TV_ANM, TV_X, TV_Y, TV_Z);
        ((CreateFn)(g_base + RVA_ANM_CREATE))(TV_ICON, NB_FX_ICON_FILE, NB_FX_ICON_ANM, TV_X, TV_Y, TV_Z + TV_HEAD + NB_FX_ICON_UP);
        g_tv.made = 1;
        g_tv.yaw = TV_YAW;
        mlog("Reisen: Konoha-Wache (%s) an (%.0f, %.0f, %.0f) angelegt", TV_ANM, TV_X, TV_Y, TV_Z);
    }
    ((RotFn)(g_base + RVA_ANM_ROT))(TV_OBJ, 0.0f, 0.0f, g_tv.yaw + 90.0f); /* wie die Laeufer: Blick + 90 */
    ((RotFn)(g_base + RVA_ANM_ROT))(TV_ICON, -90.0f, 90.0f - g_fl.cam_yaw, 0.0f); /* zur Kamera */
}
static void tv_free_ui(void) {
    if (g_tv.dlg) { nh_dialog_free(g_tv.dlg); g_tv.dlg = NULL; mlog("Reisen: Ja/Nein geschlossen (Hub-Ende)"); }
    if (g_tv.state == TV_CAP && g_sh.cap) { ((void (*)(void))(g_base + RVA_CAP_DELETE))(); g_sh.cap = 0; }
    if (g_msg_scope & NH_MSG_TRAVEL) nh_msg_scope(0);
    g_tv.state = TV_IDLE;
}
static void tv_scene(void) { g_tv.made = 0; } /* neue Stage: Anm-Objekte sind weg */
/* jedes Freilauf-Bild (Konoha): 0 = nichts, 1 = Gespraech (Figur steht) */
static int tv_step(int frames) {
    if (g_area != AREA_KONOHA) { g_tv.made = 0; return 0; }
    if (!nb_fx_ok()) return 0;
    if (frames >= WK_START) tv_place();
    int a = sh_a_pressed(), edge = a && !g_tv.prev_a;
    g_tv.prev_a = a;
    switch (g_tv.state) {
    case TV_IDLE: {
        if (!edge || !g_tv.made || g_st.obj || g_it.state || !g_fl.active) return 0;
        float dx = TV_X - g_fl.x, dy = TV_Y - g_fl.y, d2 = dx * dx + dy * dy;
        if (d2 > TV_TALK_R * TV_TALK_R || fabsf(g_fl.z - TV_Z) > 150.0f) return 0;
        float w = atan2f(dy, dx) * 180.0f / FL_PI;
        if (fabsf(fl_angdiff(w, g_fl.yaw)) > NB_TALK_ANG) return 0;
        if (g_fl.moving) { fl_anim(0); g_fl.moving = 0; }
        if (g_pose.st) pose_stop("Menue");
        g_fl.yaw = fl_angdiff(w, 0.0f); /* einander zuwenden */
        g_tv.yaw = fl_angdiff(w + 180.0f, 0.0f);
        ((void (*)(const char *, float, float, float, int, int))(g_base + RVA_CAST_DIR))(g_hub_code, 0, 0, g_fl.yaw, 0, 0);
        tv_place();
        nh_msg_scope(NH_MSG_TRAVEL); /* vor dem Anlegen: 0x813160 holt die Texte sofort */
        g_tv.dlg = nh_dialog_open("nh_tv_ask");
        if (!g_tv.dlg) { nh_msg_scope(0); mlog("Reisen: Ja/Nein-Fenster nicht angelegt"); return 0; }
        g_tv.state = TV_ASK;
        mlog("Reisen: Konoha-Wache angesprochen bei (%.0f, %.0f), Abstand %.0f - \"Moechtest du reisen?\"", g_fl.x, g_fl.y, sqrtf(d2));
        return 1;
    }
    case TV_ASK: {
        if (*(int32_t *)(g_tv.dlg + 0x1d4) != 3) return 1; /* Fenster offen */
        int r = *(int32_t *)(g_tv.dlg + 0x1d0);
        nh_dialog_free(g_tv.dlg);
        g_tv.dlg = NULL;
        g_tv.prev_a = 1; /* das A des Fensters nicht gleich fuer das Sprechfenster nehmen */
        if (r == 0 && sh_cap_begin("nh_tv_soon")) {
            g_tv.state = TV_CAP;
            mlog("Reisen: Ja - \"Reisen ist bald moeglich\"");
            return 1;
        }
        nh_msg_scope(0);
        g_tv.state = TV_IDLE;
        mlog("Reisen: %s", r == 0 ? "Ja (ohne Sprechfenster)" : r == 1 ? "Nein" : "Zurueck");
        return 1;
    }
    case TV_CAP:
        if (sh_cap_step(edge)) return 1;
        nh_msg_scope(0);
        g_tv.state = TV_IDLE;
        return 1;
    default:
        return 1;
    }
}
static int nb_blocks(float px, float py, float nx, float ny) {
    if (g_area != AREA_KONOHA) return 0;
    if (g_tv.made) { /* v85: Konoha-Wache */
        float d0 = (px - TV_X) * (px - TV_X) + (py - TV_Y) * (py - TV_Y), d1 = (nx - TV_X) * (nx - TV_X) + (ny - TV_Y) * (ny - TV_Y);
        if (d1 < NB_BODY_R * NB_BODY_R && d1 < d0) return 1;
    }
    for (int s = 0; s < NB_MAX; s++) {
        const NbSlot *b = &g_nbs[s];
        if (b->st != NBS_STAND && b->st != NBS_LAND) continue;
        float d0 = (px - b->cx) * (px - b->cx) + (py - b->cy) * (py - b->cy);
        float d1 = (nx - b->cx) * (nx - b->cx) + (ny - b->cy) * (ny - b->cy);
        if (d1 < NB_BODY_R * NB_BODY_R && d1 < d0) return 1;
    }
    return 0;
}
static void nb_free_ui(void) {
    tv_free_ui(); /* v85 */
    if (g_nb.dlg) { nh_dialog_free(g_nb.dlg); g_nb.dlg = NULL; mlog("Ninja Battle: Ja/Nein geschlossen (Hub-Ende)"); }
    if (g_msg_scope & NH_MSG_BATTLE) nh_msg_scope(0);
    if (g_nb.state == NB_ASK) g_nb.state = NB_IDLE;
}
static void nb_go(void) {
    g_nb.x = g_fl.x; g_nb.y = g_fl.y; g_nb.z = g_fl.z; g_nb.yaw = g_fl.yaw; g_nb.cam_yaw = g_fl.cam_yaw;
    g_nb.state = NB_GO;
    g_nb.pending = 1;
    if (g_nb.slot >= 0 && g_nb.slot < NB_MAX) g_nbs[g_nb.slot].fought = 1; /* v64: danach weg */
    g_fl.leaving = 1;
    bgm_stop();
    ((void (*)(int, int, float, float))(g_base + 0x5c3080))((int)0xFF000000u, 30, 0.0f, 1.0f);
    mlog("Ninja Battle: Herausforderung angenommen - Stelle (%.0f, %.0f, %.0f) gemerkt, ausblenden", g_nb.x, g_nb.y, g_nb.z);
}
/* ==== v72 Team-Formation (Nutzer: native Connections-Charakterauswahl wie Freier Kampf, nur erwachte Ninjas,
   Customizen = Kostuem, Anfuehrer wird Hub-Figur). Ablauf wie Ninja Battle: Startmenue "Team-Formation" -> Stelle merken,
   ausblenden, 0x14a -> End -> 0x3 Betreten (Hub-Oberflaeche frei) -> 0x3 Update: Roster = erwachte Ninjas,
   BattleSelectParam/advBtlSelParam (+0x598 = 2: nur Seite 1), Auswahl-Hintergrund + 3D-Modell an, PUSH 0x176
   ccSceneFreeBattleCharacterSelect (Betreten setzt die Teams selbst zurueck). DecideEnd/CancelEnd POPt mit Parameter
   (Klasse 0x19375b8, +0x3c 1 = bestaetigt / 0 = abgebrochen) auf 0x3 -> Team aus BattleSelectParam+0xF0
   (Platz k: +k*0x70 Figur, +4 Kostuem), Roster zurueck, speichern, Hub an derselben Stelle neu. */
#define SCENE_FB_CHARSEL 0x176
#define TF_PER_PAGE 24
#define TF_MAX_ENTRIES 400
static uint8_t g_tf_copies[TF_MAX_ENTRIES][ENTRY_SIZE];
static uint8_t *g_tf_ptrs[TF_MAX_ENTRIES];
static int tf_code_awake(const char *code) {
    if (!code) return 0;
    for (int i = 0; i < NJ_ALL_N; i++)
        if (!strncmp(nj_code(i), code, 4)) return nj_awake(i);
    return 0;
}
static int tf_chara_awake(int id) {
    for (int i = 0; i < NJ_ALL_N; i++) if (nj_id(i) == id) return nj_awake(i);
    return 0;
}
/* Roster der Auswahl = nur erwachte Ninjas; Plaetze neu durchnummeriert (Seite n/24, Platz n%24+1), Kostueme teilen
   den Platz ihrer Figur. Reihenfolge wie das Original (Seite, Platz). */
static int tf_install_roster(void) {
    uint8_t *mgr = *(uint8_t **)(g_base + RVA_SELPARAM_MGR);
    if (!mgr || g_roster_swapped) { mlog("Team-Formation: kein Auswahl-Verwalter / Roster schon getauscht"); return 0; }
    uint8_t **b = *(uint8_t ***)(mgr + 0x30), **e = *(uint8_t ***)(mgr + 0x38);
    int n = 0, slots = 0;
    for (int pg = 0; pg < 16; pg++)
        for (int sl = 0; sl <= 64; sl++) {
            int used = 0;
            for (uint8_t **q = b; q < e && n < TF_MAX_ENTRIES; q++) {
                uint8_t *ent = *q;
                if (!ent || *(int *)(ent + 8) != pg || *(int *)(ent + 0xc) != sl) continue;
                if (!tf_code_awake(*(const char **)ent)) continue;
                memcpy(g_tf_copies[n], ent, ENTRY_SIZE);
                *(int *)(g_tf_copies[n] + 8) = slots / TF_PER_PAGE;
                *(int *)(g_tf_copies[n] + 0xc) = slots % TF_PER_PAGE + 1;
                g_tf_ptrs[n] = g_tf_copies[n];
                n++;
                used = 1;
            }
            slots += used;
        }
    if (!n) { mlog("Team-Formation: keine erwachten Eintraege im Roster"); return 0; }
    memcpy(g_saved_vec, mgr + 0x30, sizeof g_saved_vec);
    roster_rand_lock(mgr);
    uint8_t **nb = g_tf_ptrs, **ne = g_tf_ptrs + n;
    memcpy(mgr + 0x30, &nb, 8); memcpy(mgr + 0x38, &ne, 8); memcpy(mgr + 0x40, &ne, 8);
    g_roster_swapped = 1;
    mlog("Team-Formation: Roster auf %d Eintraege / %d Figuren (erwacht) umgestellt", n, slots);
    return 1;
}
static void tf_go(void) {
    g_nb.x = g_fl.x; g_nb.y = g_fl.y; g_nb.z = g_fl.z; g_nb.yaw = g_fl.yaw; g_nb.cam_yaw = g_fl.cam_yaw;
    g_tf.pending = 1;
    g_tf.kind = 0;
    g_fl.leaving = 1;
    if (g_fl.moving) { fl_anim(0); g_fl.moving = 0; }
    bgm_stop();
    ((void (*)(int, int, float, float))(g_base + 0x5c3080))((int)0xFF000000u, 30, 0.0f, 1.0f);
    mlog("Team-Formation: Stelle (%.0f, %.0f, %.0f) gemerkt, ausblenden", g_nb.x, g_nb.y, g_nb.z);
}
/* zurueck in den Hub an die gemerkte Stelle (Hub-Figur ggf. neu) */
static void tf_back_to_hub(void) {
    g_tf.pending = 0; g_tf.pushed = 0;
    g_nb.resume = 1;
    g_area = AREA_KONOHA; g_area_next = -1; g_area_door = 1;
    nh_set_stage(NH_DEMO);
    nh_loading_start(LOADING_ICON);
    g_area_push = 1; /* 0x3 Update startet die Hub-Szene wie beim Gebietswechsel */
}
/* ==== v75 Online Profil (Nutzer: Startmenue-Punkt "Online Profil" = native Ninja-Info-Karte, alle Connections-Titel
   frei). Ablauf wie Team-Formation: ausblenden, 0x14a End -> 0x3 Update PUSH 0x1c1 ccSceneUiNetCardEditMenu (wie das
   Online-Menue 0x6970c4: [0x23182d0] = Karten-Oberflaeche des Online-Menues, wird in 0x1c1 nur geprueft) -> Karten-Menue
   POPt (0x109e330) auf 0x3 -> Hub an derselben Stelle neu. Titel = "Name"-Seite 0x1c3 (Sammlungsart 1, NetCardNameParam
   542 + 474 Bausteine title_name1/2); Besitz-Pruefung 0x5ade20(Sammlung 0x224b590, Art, ...) -> nh_coll_owned. */
#define SCENE_NETCARD_MENU 0x1c1
#define RVA_COLL_OWNED     0x5ade20
#define RVA_CARD_NAME1     0x21da01a /* int16: gewaehlter Titel-Baustein 1 (Index in der Art-1-Liste) */
#define RVA_CARD_NAME2     0x21da01c /* int16: Baustein 2 */
static const uint8_t ORIG_COLL_OWNED[5] = {0x48, 0x89, 0x5c, 0x24, 0x08}; /* mov [rsp+8], rbx */
static void *nh_coll_owned(void *coll, uintptr_t kind, void *a3, void *ret) {
    (void)coll; (void)a3; (void)ret;
    if ((int)kind == 1 && g_nh_stage != NH_OFF) return (void *)1; /* Titel-Bausteine: in Ninja Heroes alle besessen */
    return NULL;
}
/* v80 (Absturz 21:53 exe+0x7c4313 nach v79): Karten-Aufbau 0x7c4270 (aus 0x7c04b0, "Meistgespielt") ruft fuer jeden
   Platz 0x7c430b: 0x b31950([[0x21d7490]+0x20], Kennung u16 aus [karte+0xa8]) und liest das Ergebnis +4/+8 OHNE
   Null-Pruefung - auch fuer leere Plaetze (Anzahl-Byte +0xa erst danach geprueft). Unbekannte Kennung -> Absturz.
   Der Aufruf geht ueber ein Sprungbrett auf nh_card_rec: Original; bei NULL erster Eintrag der Liste [+0x208] bzw.
   fester Ersatz-Datensatz (Naruto, Kostuem 0). Andere Aufrufer von 0xb31950 bleiben unveraendert. */
#define RVA_CARD_REC_CALL 0x7c430b
#define RVA_CHARA_REC     0xb31950
static uint8_t *g_tramp; /* vorlaeufige Definition, siehe hook_prefix_ex */
static size_t g_tramp_used;
static uint8_t g_card_rec_fb[0x40] __attribute__((aligned(16)));
static unsigned g_card_rec_fixes;
void *nh_card_rec(uint8_t *tbl, unsigned id) {
    void *(*orig)(void *, unsigned) = (void *(*)(void *, unsigned))(g_base + RVA_CHARA_REC);
    void *r = orig(tbl, id & 0xffff);
    if (r) return r;
    uint8_t *b = NULL, *e = NULL;
    if (tbl && safe_read(tbl + 0x208, &b, 8) && safe_read(tbl + 0x210, &e, 8) && b && b < e)
        r = orig(tbl, *(uint32_t *)(b + 8));
    if (!r) { *(int32_t *)(g_card_rec_fb + 4) = 46; *(int32_t *)(g_card_rec_fb + 8) = 0; r = g_card_rec_fb; }
    if (g_card_rec_fixes++ < 8) mlog("Online Profil: Meistgespielt-Kennung %u unbekannt - Ersatz (Absturz verhindert)", id & 0xffff);
    return r;
}
static void patch_card_rec(void) {
    uint8_t *site = g_base + RVA_CARD_REC_CALL;
    int32_t rel;
    memcpy(&rel, site + 1, 4);
    if (site[0] != 0xe8 || site + 5 + rel != g_base + RVA_CHARA_REC) {
        mlog("FEHLER: v80 Karten-Datensatz-Aufruf passt nicht zur EXE-Version, nicht gepatcht");
        return;
    }
    uint8_t *tr = g_tramp + g_tramp_used, *p = tr;
    void *h = (void *)nh_card_rec;
    *p++ = 0x48; *p++ = 0xb8; memcpy(p, &h, 8); p += 8; /* mov rax, nh_card_rec */
    *p++ = 0xff; *p++ = 0xe0;                            /* jmp rax (Argumente rcx/edx unveraendert) */
    g_tramp_used += ((size_t)(p - tr) + 15) & ~(size_t)15;
    uint8_t call[5] = {0xe8};
    rel = (int32_t)((intptr_t)tr - (intptr_t)(site + 5));
    memcpy(call + 1, &rel, 4);
    write_code(site, call, 5);
    mlog("v80 Online Profil: Meistgespielt-Datensatz abgesichert");
}
/* v80 Anpassungen im Kampf (Nutzer: "Anpassung funktioniert nicht"). Zubehoer haengt 0x950a10(kampf, Seite, Mitglied,
   Spieler) an die Kampf-Figur: Anpassungs-Nummer aus [kampf+0x131d10 + (Seite*3+Mitglied)*4] (-1 = kein Zubehoer),
   Satz = 0x225e1f8 + Figurindex*0x78 + 8 + Nummer*0x1c (gespeicherte Anpassungen 1..4 je Figur). Die Figurenwahl
   schreibt die Nummer dort und in Platz+0x2c (0x7564a1, aus Seite+0x444 = Wahl im Anpassungs-Schritt, Seite+0x404).
   Unser Ninja Battle baut den Kampf selbst (nb_battle_start) - die Liste blieb -1. Vorschalthaken: im Ninja Battle
   (g_nb.pending == 3) Seite 0 = Spielerteam -> Nummer aus dem gemerkten Platz (+0x28). */
#define RVA_ACC_ATTACH 0x950a10
/* v81 (Log Test v80: "Anpassung ... je Mitglied 0/-1/-1", Platz roh +0x28 = -1, +0x2c = 0): 0x7560d0 schreibt die
   Nummer nach [Platz+4 +0x28] = Platz+0x2c (r14 = Platz+4). Platz+8 = Farbe (0x754caa: Seite+0x408 -> Platz+0x38-0x30). */
#define TEAM_CUST  0x2c
#define TEAM_COLOR 0x08
static const uint8_t ORIG_ACC_ATTACH[5] = {0x40, 0x55, 0x53, 0x56, 0x57}; /* push rbp; push rbx; push rsi; push rdi */
static unsigned g_acc_logs;
static int hx_mgr_inst(int side, int key, unsigned long long *sig);
void nh_acc_attach(uint8_t *obj, int side, int member, void *ret) {
    (void)ret;
    if (g_nb.pending != 3 || !obj || side != 0 || member < 0 || member > 2) return;
    int cust = -1;
    if (g_team_id[member] > 0 && g_team_raw_ok[member] && *(int32_t *)g_team_raw[member] == g_team_id[member])
        cust = *(int32_t *)(g_team_raw[member] + TEAM_CUST); /* v81: +0x2c (v80 falsch +0x28) */
    if (cust < -1 || cust > 7) cust = -1;
    int32_t *slot = (int32_t *)(obj + 0x131d10) + member, old = -2;
    safe_read(slot, &old, 4);
    if (cust >= 0) *slot = cust;
    /* v89 (Nutzer: "Zubehoer wird manchmal im Kampf nicht angezeigt"; Hub-Befund: alter Eintrag (Seite, Figur) im
       Zubehoer-Verwalter verhindert das Anlegen): vor dem Anhaengen entfernen */
    int stale = -1;
    if (cust >= 0 && g_team_id[member] > 0 && (stale = hx_mgr_inst(0, g_team_id[member], NULL)) >= 0) {
        uint8_t *mgr = NULL;
        if (safe_read(g_base + 0x21d75f0, &mgr, 8) && mgr)
            ((void (*)(void *, int, int))(g_base + 0x11e3a0))(mgr, 0, g_team_id[member]);
    }
    if (g_acc_logs++ < 12)
        mlog("Ninja Battle: Anpassung Platz %d (Figur %d) -> Nummer %d (vorher %d)%s", member, g_team_id[member], cust, old,
             stale >= 0 ? " - alter Zubehoer-Eintrag entfernt" : "");
}
/* v81 Hub-Figur: Farbe + Anpassung (Zubehoer) wie in der Figurenwahl (Nutzer nach Test v80: "Outfits und Farbe sowie
   Anpassung sind im Hub immer noch nicht sichtbar").
   Farbe: Platz+8 (Auswahl SetColorIndex -> Seite+0x408). Texturen "<name>_#<f+1>" in data/spc/<modell>bod1_col<f+1>.xfbin;
   Farbe setzen mit 0x5f5890([figur+0x208], f) (wie 0x63996e/0x6496d1; Byte +0xe68 gibt es nur beim ccPlayer).
   Anpassung: Platz+0x2c = Nummer; Satz 0x225e1f8 + 0x867a00(tbl, &figur, &kostuem)*0x78 + 8 + Nummer*0x1c, Ganzzahlen 2..6 =
   Zubehoer-Kennungen (-1 = leer). Kennung -> Eintrag in [0x21d75c0]+0x30..+0x38 mit +0x38 == 0xb und +0x34 == Kennung,
   Name [+0x48] -> data/accessory/<name>.xfbin. Anhaengen wie 0x7203d0 (Auswahl): 0x14c0b0([0x21d75e0], figur, kostuem,
   "bod1"), je Zubehoer 0x11e960(mgr [0x21d75f0], 0x1294c00(0x9709330, datei), [[spieler+0x208]+0x20], name, "<modell>bod1",
   platz, seite, figur, 0), dann 0x11fc60(mgr, seite, figur). Seite 0. Beim Verlassen 0x11e3a0(mgr, 0, figur) (ClearAccesory),
   sonst haengen die Zubehoer-Objekte an einer geloeschten Figur. Dateien bleiben geladen, bis die Hub-Figur andere braucht. */
#define RVA_PL_SET_COLOR   0x5f5890
#define RVA_MODEL_NAME     0x59ad20 /* v82: (Figur, Kostuem) -> "8itb" */
#define RVA_CUST_INDEX     0x867a00
#define RVA_ACC_ATTACH_PRM 0x14c0b0
#define RVA_ACC_CREATE     0x11e960
#define RVA_ACC_REFRESH    0x11fc60
#define RVA_ACC_CLEAR      0x11e3a0
#define RVA_XF_HANDLE      0x1294c00
#define RVA_XF_HANDLE_MGR  0x9709330
#define RVA_FILE_EXISTS    0x12a7a50
#define HX_MAXF 6
static struct {
    int st, frames, color, cust, chara, costume, nacc, attached, att_chara;
    char model[16], file[HX_MAXF][72], name[HX_MAXF][48];
    int nfile, accf[HX_MAXF];
    char loaded[HX_MAXF][72];
    int nloaded;
    uint8_t *wpm;                 /* v85 Waechter: Modell beim Anhaengen */
    int wframes, wn, wreatt, wlogs;
    unsigned long long wsig;
    ULONGLONG wtick;
} g_hx;
static void hx_clear(const char *why) {
    if (!g_hx.attached) return;
    uint8_t *mgr = NULL;
    if (safe_read(g_base + 0x21d75f0, &mgr, 8) && mgr)
        ((void (*)(void *, int, int))(g_base + RVA_ACC_CLEAR))(mgr, 0, g_hx.att_chara);
    g_hx.attached = 0;
    mlog("Hub-Figur: Zubehoer entfernt (%s)", why);
}
static void hx_unload_all(void) {
    uint8_t *rm = *(uint8_t **)(g_base + RVA_XF_RESMGR);
    if (rm && g_hx.nloaded) {
        int fl = xf_flag();
        for (int k = 0; k < g_hx.nloaded; k++)
            ((void (*)(void *, const char *, int))(g_base + RVA_XF_UNLOAD))(*(void **)(rm + 8), g_hx.loaded[k], fl);
        mlog("Hub-Figur: %d Farb-/Zubehoer-Dateien entladen", g_hx.nloaded);
    }
    g_hx.nloaded = 0;
}
static void hx_scene(void) { /* neue Hub-Szene: Zustand neu, Dateien bleiben */
    hx_clear("neue Szene");
    g_hx.st = 0; g_hx.frames = 0; g_hx.wreatt = 0; g_hx.wlogs = 0;
}
static int hx_is_loaded(const char *p) {
    uint8_t *rm = *(uint8_t **)(g_base + RVA_XF_RESMGR);
    return rm && ((int (*)(void *, const char *))(g_base + RVA_RES_IS_LOADED))(*(void **)(rm + 8), p);
}
/* Zubehoer-Kennungen der gewaehlten Anpassung -> Dateinamen (0 = keine) */
static int hx_acc_names(int chara, int costume, int cust) {
    uint8_t *gm = NULL, *tbl = NULL, *im = NULL, **b = NULL, **e = NULL;
    g_hx.nacc = 0;
    if (cust < 0 || cust > 7 || !safe_read(g_base + 0x21d7490, &gm, 8) || !gm || !safe_read(gm + 0x130, &tbl, 8) || !tbl) return 0;
    int c = chara, k = costume;
    int idx = ((int (*)(void *, int *, int *))(g_base + RVA_CUST_INDEX))(tbl, &c, &k);
    if (idx <= 0 || idx > 4000) { mlog("Hub-Figur: Anpassungs-Satz fuer Figur %d Kostuem %d nicht gefunden (%d)", chara, costume, idx); return 0; }
    int32_t ids[7];
    if (!safe_read(g_base + 0x225e1f8 + (size_t)idx * 0x78 + 8 + (size_t)cust * 0x1c, ids, sizeof ids)) return 0;
    if (!safe_read(g_base + 0x21d75c0, &im, 8) || !im || !safe_read(im + 0x30, &b, 8) || !safe_read(im + 0x38, &e, 8) || !b || e < b) {
        mlog("Hub-Figur: Sammlungs-Liste fehlt - kein Zubehoer");
        return 0;
    }
    size_t n = (size_t)(e - b);
    for (int s = 2; s < 7; s++) {
        if (ids[s] < 0) continue;
        const char *nm = NULL;
        for (size_t i = 0; i < n && !nm; i++) {
            uint8_t *it = NULL;
            int32_t ty = 0, id = 0;
            if (safe_read(b + i, &it, 8) && it && safe_read(it + 0x38, &ty, 4) && ty == 0xb && safe_read(it + 0x34, &id, 4) &&
                id == ids[s])
                safe_read(it + 0x48, &nm, 8);
        }
        char tmp[48] = "";
        for (int q = 0; nm && q < 47 && safe_read(nm + q, &tmp[q], 1) && tmp[q]; q++) {}
        tmp[47] = 0;
        if (!tmp[0]) { mlog("Hub-Figur: Zubehoer-Kennung %d (Platz %d) ohne Namen", ids[s], s - 2); continue; }
        g_hx.accf[g_hx.nacc] = s - 2;
        snprintf(g_hx.name[g_hx.nacc], sizeof g_hx.name[0], "%s", tmp);
        g_hx.nacc++;
    }
    mlog("Hub-Figur: Anpassung %d (Satz %d) -> Kennungen %d/%d/%d/%d/%d, %d Zubehoer", cust, idx, ids[2], ids[3], ids[4], ids[5],
         ids[6], g_hx.nacc);
    return g_hx.nacc;
}
/* v86 (Log v85: Modell +0x32d8 war vom ersten Bild an 0 - falsches Feld; Felder blieben richtig): Das Zubehoer liegt
   im Verwalter [0x21d75f0]: std::map Seite (Objekt mgr+0x20, Kopf [mgr+0x38], Knoten-Schluessel +0x20) -> innere map
   Figur (Kopf [Knoten+0x40]) -> Knoten mit Feld [+0x40] = 11 Plaetze (Zubehoer-Modelle; je +0xe4/+0xe8 Zeichnen).
   Gezeichnet/nachgefuehrt jedes Bild ueber 0x5fa800 -> 0x120a90/0x11fa90(mgr, Modell+0x32e0, Modell+0x18).
   Entfernt wird nur ueber ClearAccesory 0x11e3a0(mgr, Seite, Figur) - Aufrufer u. a. Modell-Abbau 0x5f3965/0x5fa308
   (Seite/Figur aus DEM abgebauten Modell!) und 0x647a89 (ccCharacter). Ein Herausforderer mit derselben Figur (gleicher
   Schluessel Seite 0 / Figur) loescht beim Wegspringen so auch unser Zubehoer. Daher: Haken auf 0x11e3a0 - waehrend
   die Hub-Figur Zubehoer traegt, fremde Aufrufe fuer (0, unsere Figur) ueberspringen und mit Aufrufer loggen. */
#define HX_REATT 10
#define RVA_ACC_MGR 0x21d75f0
static uint8_t *rb_find(uint8_t *head, int32_t key) {
    uint8_t *n = NULL, *res = head;
    if (!head || !safe_read(head + 8, &n, 8)) return NULL;
    for (int i = 0; i < 64 && n; i++) {
        uint8_t nil = 1;
        int32_t k = 0;
        if (!safe_read(n + 0x19, &nil, 1) || nil || !safe_read(n + 0x20, &k, 4)) break;
        if (k < key) { if (!safe_read(n + 0x10, &n, 8)) return NULL; }
        else { res = n; if (!safe_read(n, &n, 8)) return NULL; }
    }
    int32_t rk = 0;
    if (res == head || !safe_read(res + 0x20, &rk, 4) || key < rk) return NULL;
    return res;
}
/* Zahl der Zubehoer-Objekte im Verwalter fuer (Seite, Figur), -1 = kein Eintrag; sig = Zeichen-Merker je Platz */
static int hx_mgr_inst(int side, int key, unsigned long long *sig) {
    uint8_t *mgr = NULL, *head = NULL, *node, *ihead = NULL, *in, *arr = NULL;
    if (sig) *sig = 0;
    if (!safe_read(g_base + RVA_ACC_MGR, &mgr, 8) || !mgr || !safe_read(mgr + 0x38, &head, 8) || !head) return -1;
    if (!(node = rb_find(head, side)) || !safe_read(node + 0x40, &ihead, 8) || !(in = rb_find(ihead, key))) return -1;
    if (!safe_read(in + 0x40, &arr, 8) || !arr) return 0;
    int n = 0;
    for (int i = 0; i < 11; i++) {
        uint8_t *a = NULL;
        if (!safe_read(arr + 8 * i, &a, 8) || !a) continue;
        n++;
        int32_t e0 = 0, e4 = 0, e8 = 0;
        safe_read(a + 0xe0, &e0, 4);
        safe_read(a + 0xe4, &e4, 4);
        safe_read(a + 0xe8, &e8, 4);
        if (sig) *sig |= (unsigned long long)((e0 != 0) | ((e4 != 0) << 1) | ((e8 != 0) << 2)) << (3 * i);
    }
    return n;
}
static int g_acc_clear_logs, g_acc_clear_blocked;
/* Haken vor 0x11e3a0: 1 = ueberspringen */
int nh_acc_clear(void *mgr, int side, int key, uint8_t *ret) {
    (void)mgr;
    int ours = ret < g_base || ret >= g_base + 0x4000000; /* eigener Aufruf aus der DLL (hx_clear) */
    int watch = g_hx.st == 3 && g_hx.attached && side == 0 && key == g_hx.att_chara && !g_fl.leaving &&
                GetTickCount64() - g_hx.wtick <= 250; /* Hub-Figur lief eben noch (nicht beim Szenen-Abbau) */
    if (watch) { /* unsere Figur muss noch dieselbe sein - sonst ist es ihr eigener Abbau */
        uint8_t *cast = nb_cast(g_hub_code), *m = NULL, *pm = NULL;
        watch = cast && safe_read(cast + 0x70, &m, 8) && m && safe_read(m + 0x208, &pm, 8) && pm == g_hx.wpm;
    }
    if (watch && !ours) {
        g_acc_clear_blocked++;
        if (g_acc_clear_logs++ < 40)
            mlog("Hub-Figur: ClearAccesory(Seite %d, Figur %d) von exe+%llx UEBERSPRUNGEN (unser Zubehoer bleibt, %d. Mal)", side,
                 key, (unsigned long long)(ret - g_base), g_acc_clear_blocked);
        return 1;
    }
    if (g_hx.attached && g_acc_clear_logs < 40 && !ours) {
        g_acc_clear_logs++;
        mlog("Hub-Figur: ClearAccesory(Seite %d, Figur %d) von exe+%llx (nicht unseres)", side, key,
             (unsigned long long)(ret - g_base));
    }
    return 0;
}
static const uint8_t ORIG_ACC_CLEAR[5] = {0x48, 0x89, 0x5c, 0x24, 0x20}; /* mov [rsp+0x20], rbx */
static void hx_watch(uint8_t *pm) {
    int32_t side = -2, key = -2;
    unsigned long long sig = 0;
    g_hx.wframes++;
    g_hx.wtick = GetTickCount64();
    if (pm != g_hx.wpm) {
        if (g_hx.wlogs++ < 40) mlog("Hub-Figur: Modell gewechselt (%p -> %p) nach %d Bildern - Zubehoer neu", g_hx.wpm, pm, g_hx.wframes);
        if (g_hx.wreatt++ < HX_REATT) g_hx.st = 2; else g_hx.st = 9;
        return;
    }
    safe_read(pm + 0x32e0, &side, 4);
    safe_read(pm + 0x18, &key, 4);
    int n = hx_mgr_inst(0, g_hx.chara, &sig);
    if (g_hx.wframes == 3 && n <= 0) { /* v89: gleich nach dem Anhaengen leer -> nochmal (mit Aufraeumen) */
        if (g_hx.wreatt++ < HX_REATT) {
            mlog("Hub-Figur: Zubehoer nach dem Anhaengen nicht im Verwalter (%d) - haenge neu an (%d. Mal)", n, g_hx.wreatt);
            g_hx.st = 2;
        } else { mlog("Hub-Figur: Zubehoer bleibt leer - Waechter aus"); g_hx.st = 9; }
        return;
    }
    if (side != 0 && side >= -1 && side <= 3) {
        if (g_hx.wlogs++ < 40) mlog("Hub-Figur: Modell-Seite %d -> 0 zurueck (Bild %d)", side, g_hx.wframes);
        *(int32_t *)(pm + 0x32e0) = 0;
    }
    if (key != g_hx.chara && key >= 0 && key < 2000) {
        if (g_hx.wlogs++ < 40) mlog("Hub-Figur: Modell-Figur %d -> %d zurueck (Bild %d)", key, g_hx.chara, g_hx.wframes);
        *(int32_t *)(pm + 0x18) = g_hx.chara;
    }
    if (n != g_hx.wn || sig != g_hx.wsig) {
        if (g_hx.wlogs++ < 40)
            mlog("Hub-Figur: Zubehoer im Verwalter %d -> %d, Merker e0/e4/e8 %llx -> %llx (Bild %d, Seite %d, Figur %d)", g_hx.wn, n,
                 g_hx.wsig, sig, g_hx.wframes, side, key);
        if (g_hx.wn > 0 && n <= 0) {
            if (g_hx.wreatt++ < HX_REATT) {
                mlog("Hub-Figur: Zubehoer verschwunden - haenge neu an (%d. Mal)", g_hx.wreatt);
                g_hx.st = 2;
            } else { mlog("Hub-Figur: Zubehoer verschwindet immer wieder - Waechter aus"); g_hx.st = 9; }
        }
        g_hx.wn = n;
        g_hx.wsig = sig;
    } else if (g_hx.wframes == 1 || g_hx.wframes == 30 || g_hx.wframes == 120 || g_hx.wframes == 600 || g_hx.wframes % 3600 == 0)
        mlog("Hub-Figur: Bild %d - %d Zubehoer im Verwalter (Merker %llx), Seite %d, Figur %d, %d fremde Loeschungen abgefangen",
             g_hx.wframes, n, sig, side, key, g_acc_clear_blocked);
}
static void hx_step(void) {
    if (g_hx.st >= 9 || g_fl.leaving) return;
    uint8_t *cast = nb_cast(g_hub_code), *m = NULL, *pm = NULL;
    if (!cast || !safe_read(cast + 0x70, &m, 8) || !m || !safe_read(m + 0x208, &pm, 8) || !pm) {
        if (++g_hx.frames == 600) { mlog("Hub-Figur: Figur-Objekt fehlt nach 600 Bildern - Farbe/Zubehoer aus"); g_hx.st = 9; }
        return;
    }
    if (g_hx.st == 0) {
        inv_load(); /* v84 (Test v83: Farbe nach Neustart weg - beim ersten Hub-Bild war das Team noch nicht geladen) */
        int lead = g_team_id[0] > 0 && g_team_id[0] == g_hub_chara && g_team_cos[0] == g_hub_costume && g_team_raw_ok[0] &&
                   *(int32_t *)g_team_raw[0] == g_team_id[0];
        int32_t pc = -1, pk = -1;
        /* v82 (Log v81: Modell '' bzw. Muell, "Spieler-Kostuem" 2000): [cast+0x70] ist ccCharacter (0x5cac80, 0x11b8 Byte,
           Figur +0xcc8, Kostuem +0xccc), kein ccPlayer; +0x208 = Modell (Klasse wie 0x5f5890). Modellname wie 0x5cbfb0:
           0x59ad20(Figur, Kostuem) (Kostuem 0 = Hub-Code, Szene per ccCreateCastByChunk). */
        safe_read(m + 0xcc8, &pc, 4);
        safe_read(m + 0xccc, &pk, 4);
        g_hx.model[0] = 0;
        if (g_hub_costume > 0) {
            const char *mn = ((const char *(*)(int, int))(g_base + RVA_MODEL_NAME))(g_hub_chara, g_hub_costume);
            char t[8] = "";
            if (mn && safe_read(mn, t, 7)) {
                t[7] = 0;
                int ok = t[0] != 0;
                for (int q = 0; t[q]; q++)
                    ok &= (t[q] >= '0' && t[q] <= '9') || (t[q] >= 'a' && t[q] <= 'z');
                if (ok) snprintf(g_hx.model, sizeof g_hx.model, "%s", t);
            }
        }
        g_hx.chara = g_hub_chara; g_hx.costume = g_hub_costume;
        g_hx.color = lead ? *(int32_t *)(g_team_raw[0] + TEAM_COLOR) : 0;
        g_hx.cust = lead ? *(int32_t *)(g_team_raw[0] + TEAM_CUST) : -1;
        if (g_hx.color < 0 || g_hx.color > 3) g_hx.color = 0;
        (void)pc;
        mlog("Hub-Figur: %s Figur %d Kostuem %d (Objekt: Figur %d Kostuem %d), Modell '%s', Farbe %d, Anpassung %d%s", g_hub_code,
             g_hx.chara, g_hx.costume, pc, pk, g_hx.model[0] ? g_hx.model : g_hub_code, g_hx.color, g_hx.cust,
             lead ? "" : " (nicht der Team-Anfuehrer)");
        const char *mdl = g_hx.model[0] ? g_hx.model : g_hub_code;
        g_hx.nfile = 0;
        if (g_hx.color > 0) {
            char p[72];
            snprintf(p, sizeof p, "data/spc/%sbod1_col%d.xfbin", mdl, g_hx.color + 1);
            if (((int (*)(const char *))(g_base + RVA_FILE_EXISTS))(p)) snprintf(g_hx.file[g_hx.nfile++], sizeof g_hx.file[0], "%s", p);
            else { mlog("Hub-Figur: %s fehlt - Grundfarbe", p); g_hx.color = 0; }
        }
        hx_acc_names(g_hx.chara, g_hx.costume, g_hx.cust);
        for (int i = 0; i < g_hx.nacc && g_hx.nfile < HX_MAXF; i++)
            snprintf(g_hx.file[g_hx.nfile++], sizeof g_hx.file[0], "data/accessory/%s.xfbin", g_hx.name[i]);
        if (!g_hx.nfile) { g_hx.st = 9; return; }
        /* andere Dateien als bisher geladen -> alte entladen (alte Figur ist weg) */
        int same = g_hx.nloaded == g_hx.nfile;
        for (int i = 0; same && i < g_hx.nfile; i++) same = !strcmp(g_hx.file[i], g_hx.loaded[i]);
        if (!same) {
            hx_unload_all();
            uint8_t *rm = *(uint8_t **)(g_base + RVA_XF_RESMGR);
            if (!rm) { g_hx.st = 9; return; }
            for (int i = 0; i < g_hx.nfile; i++) {
                ((void (*)(void *, const char *, int, int))(g_base + RVA_XF_LOAD))(*(void **)(rm + 8), g_hx.file[i], 2, 1);
                snprintf(g_hx.loaded[i], sizeof g_hx.loaded[0], "%s", g_hx.file[i]);
            }
            g_hx.nloaded = g_hx.nfile;
            mlog("Hub-Figur: lade %d Datei(en) (%s ...)", g_hx.nfile, g_hx.file[0]);
        }
        g_hx.st = 1; g_hx.frames = 0;
        return;
    }
    if (g_hx.st == 1) {
        for (int i = 0; i < g_hx.nfile; i++)
            if (!hx_is_loaded(g_hx.file[i])) {
                if (++g_hx.frames == 900) { mlog("Hub-Figur: %s nach 900 Bildern nicht geladen - aus", g_hx.file[i]); g_hx.st = 9; }
                return;
            }
        g_hx.st = 2;
    }
    if (g_hx.st == 2) {
        hx_clear("neu anhaengen"); /* v85: nur beim Waechter-Neuanhaengen gesetzt */
        if (g_hx.color > 0) {
            ((void (*)(void *, int))(g_base + RVA_PL_SET_COLOR))(pm, g_hx.color);
            mlog("Hub-Figur: Farbe %d gesetzt", g_hx.color);
        }
        uint8_t *mgr = NULL, *pmgr = NULL, *ok = NULL, *mdlobj = NULL;
        if (g_hx.nacc && safe_read(g_base + 0x21d75f0, &mgr, 8) && mgr && safe_read(g_base + 0x21d75e8, &ok, 8) && ok &&
            safe_read(pm + 0x20, &mdlobj, 8) && mdlobj) {
            const char *mdl = g_hx.model[0] ? g_hx.model : g_hub_code;
            char att[24];
            snprintf(att, sizeof att, "%sbod1", mdl);
            /* v89 (Log v88: nach Spielstart und nach dem Kampf "3 von 3 angehaengt", aber "Zubehoer im Verwalter -1 -> 0";
               nach unserem eigenen ClearAccesory beim Hub-Verlassen klappte es): ein alter Eintrag (Seite 0, Figur) im
               Verwalter verhindert das Anlegen -> vorher entfernen */
            int old_n = hx_mgr_inst(0, g_hx.chara, NULL);
            if (old_n >= 0) {
                ((void (*)(void *, int, int))(g_base + RVA_ACC_CLEAR))(mgr, 0, g_hx.chara);
                mlog("Hub-Figur: alter Zubehoer-Eintrag (Seite 0, Figur %d, %d Objekte) vor dem Anhaengen entfernt", g_hx.chara, old_n);
            }
            if (safe_read(g_base + 0x21d75e0, &pmgr, 8) && pmgr)
                ((void (*)(void *, int, int, const char *))(g_base + RVA_ACC_ATTACH_PRM))(pmgr, g_hx.chara, g_hx.costume, "bod1");
            int made = 0;
            for (int i = 0; i < g_hx.nacc; i++) {
                char p[72];
                snprintf(p, sizeof p, "data/accessory/%s.xfbin", g_hx.name[i]);
                void *xf = ((void *(*)(void *, const char *))(g_base + RVA_XF_HANDLE))(g_base + RVA_XF_HANDLE_MGR, p);
                if (!xf) { mlog("Hub-Figur: %s nicht im Speicher", p); continue; }
                ((void (*)(void *, void *, void *, const char *, const char *, int, int, int, int))(g_base + RVA_ACC_CREATE))(
                    mgr, xf, mdlobj, g_hx.name[i], att, g_hx.accf[i], 0, g_hx.chara, 0);
                made++;
            }
            ((void (*)(void *, int, int))(g_base + RVA_ACC_REFRESH))(mgr, 0, g_hx.chara);
            /* v83 (Test v82: "3 von 3 angehaengt", aber unsichtbar): die Auswahl setzt danach [figur+0x208]+0x32e0 = Seite
               (0x950f44); das Modell holt sein Zubehoer jedes Bild mit 0x120a90(mgr, [+0x32e0], [+0x18]). Neue Modelle
               haben -1 (0x5f27f2) -> nichts zu zeichnen. */
            int32_t side_old = -2, mkey = -2;
            safe_read(pm + 0x32e0, &side_old, 4);
            safe_read(pm + 0x18, &mkey, 4);
            if (side_old >= -1 && side_old <= 3) *(int32_t *)(pm + 0x32e0) = 0; /* nur bei plausiblem Feld (-1 neu, 0..3 Seite) */
            /* v84 (Log v83: "Modell-Figur 0 (ANDERS als die Figur!)", weiter unsichtbar): Szenen per ccCreateCastByChunk haben
               im Modell Figur 0 - der Abruf 0x120a90(mgr, Seite, [+0x18]) fand unter (0, 0) nichts. Figur eintragen. */
            if (mkey == 0) *(int32_t *)(pm + 0x18) = g_hx.chara;
            g_hx.attached = 1; g_hx.att_chara = g_hx.chara;
            mlog("Hub-Figur: %d von %d Zubehoer angehaengt (%s), Modell-Seite %d -> 0, Modell-Figur %d%s", made, g_hx.nacc, att,
                 side_old, mkey, mkey == g_hx.chara ? "" : mkey == 0 ? " -> Figur eingetragen" : " (ANDERS als die Figur!)");
            /* v85 (Test v84: "Zubehoer ganz kurz gesehen, dann wieder verschwunden"): Waechter (Zustand 3) */
            if (made) { g_hx.st = 3; g_hx.wpm = pm; g_hx.wframes = 0; g_hx.wn = -1; g_hx.wsig = 0; return; }
        } else if (g_hx.nacc) mlog("Hub-Figur: Zubehoer-Verwalter fehlt - kein Zubehoer");
        g_hx.st = 9;
        return;
    }
    if (g_hx.st == 3) hx_watch(pm);
}
static void op_go(void) {
    g_nb.x = g_fl.x; g_nb.y = g_fl.y; g_nb.z = g_fl.z; g_nb.yaw = g_fl.yaw; g_nb.cam_yaw = g_fl.cam_yaw;
    g_tf.pending = 1;
    g_tf.kind = 1;
    g_fl.leaving = 1;
    if (g_fl.moving) { fl_anim(0); g_fl.moving = 0; }
    bgm_stop();
    ((void (*)(int, int, float, float))(g_base + 0x5c3080))((int)0xFF000000u, 30, 0.0f, 1.0f);
    mlog("Online Profil: Stelle (%.0f, %.0f, %.0f) gemerkt, ausblenden", g_nb.x, g_nb.y, g_nb.z);
}
/* v75c (Nutzer: erst die Karte wie im Online-Menue, C = Bearbeiten darueber): Karten-Ansicht ccUiFlashNetCard =
   Einzelstueck des Netzwerk-Verwalters (Getter 0x83afd0([0x21c29c0])). Oeffnen wie 0x7b07b0: 0x7c25c0 (eigene
   Kartendaten), vt[4] 0x7bfbd0 (Aufbau, Zustand +0x288), Eingabe an/aus 0x7c27d0(karte, 0/1) (+0x148). Besitzer ruft
   jedes Bild vt[6] 0x7bd6b0 (Zustaende), 0x7c1bf0 = fertig (+0x288 == 0, Q/Schliessen laeuft in der Karte selbst).
   C setzt Karte+0x54 Bit 1 -> Online-Menue (0x616b04): Eingabe aus, +0x54 = 0, Zustand 0xc -> PUSH 0x1c1 mit
   [0x23182d0] = Karte (Bearbeiten-Szenen frischen sie beim Verlassen auf). */
#define RVA_NETMGR          0x21c29c0
#define RVA_NETCARD_GET     0x83afd0
#define RVA_NETMGR_CREATE   0x83ad30
#define RVA_NETCARD_DEFAULT 0x7c25c0 /* Standard-Karte (nie bearbeitet) */
#define RVA_NETCARD_OWN     0x7c2ac0 /* eigene Karte aus dem Spielstand */
#define RVA_NETCARD_OPEN    0x7c2030 /* (karte, 0 = ohne Netz): +0x288 = 1, laedt eigene Daten neu, setzt +0x274 */
#define RVA_NETCARD_INPUT   0x7c27d0
#define RVA_NETCARD_ENDED   0x7c1bf0
#define RVA_NETCARD_EDITREF 0x23182d0
/* v75f: Test v75e ABSTURZ exe+625a1d beim Einblenden (Zustand 3): Karte liest den Rang ueber die Rang-Tabelle
   Netzwerk-Verwalter+0x182ed8 (0x845bd0 -> 0x6259d0); Tabelle da, aber 0 Eintraege -> Index -1. Die Tabelle fuellt
   0x625640 aus "data/network/NetRankParam.xfbin" - die Datei laedt sonst nur ccSceneNetTitleStorage beim Online-Start
   (0x89d8a9). Daher: eigener Datei-Lader wie 0x196f90 (0x1272600(0x40) + Ctor 0x127c090, Datei 0x127cb30, fertig
   0x127ca80), bleibt geladen (Tabelle zeigt in die Datei); dann 0x83b8e0(net) (legt an + fuellt) bzw. 0x625640. */
#define RVA_LOADER_CTOR     0x127c090
#define RVA_LOADER_ADD      0x127cb30
#define RVA_NET_RANK_CREATE 0x83b8e0
#define RVA_NET_RANK_LOAD   0x625640
#define NET_RANK_TAB        0x182ed8
static void *g_rank_ld;
/* v75g: Test v75f - Karte ohne Info-Feld (nur Hintergrund, Figur, Tastenhilfe). Das Feld (all_card_1, SetCard1P) ist
   net_card.swf; vt[4] 0x7bfbd0 legt den Film daraus an (0x72b870(.., [0x20117e0] = net_card.swf, 1, 5, 0) -> +0x2d8) -
   nur einmal (+0x268). Die Datei laedt sonst der Online-Modus (Verwalter-Liste 0x2032e90 bzw. 0x6d4df0: net_rank.swf +
   net_card.swf ueber einen Flash-Lader). Daher eigener Flash-Lader 0x72b8d0 (bleibt), 0xc0fb10 anfordern, 0xc0f9a0 fertig. */
#define NC_SWF_CARD "data/ui/flash/FLASH_PLAT/net_card/net_card.swf"
#define NC_SWF_RANK "data/ui/flash/FLASH_PLAT/net_rank/net_rank.swf"
static void *g_nc_fl;
static int op_rank_ok(uint8_t *net) {
    uint8_t *t = *(uint8_t **)(net + NET_RANK_TAB);
    return t && *(uint32_t *)(t + 0x20) > 0;
}
/* 1 = Tabelle gefuellt, 0 = Datei laedt noch, -1 = Fehler */
static int op_rank_step(uint8_t *net) {
    if (!g_nc_fl) {
        g_nc_fl = ((void *(*)(const char *))(g_base + 0x72b8d0))("NinjaHeroesNetCard");
        if (!g_nc_fl) { mlog("Online Profil: kein Flash-Lader"); return -1; }
        ((void (*)(void *, const char *, int))(g_base + 0xc0fb10))(g_nc_fl, NC_SWF_RANK, 0);
        ((void (*)(void *, const char *, int))(g_base + 0xc0fb10))(g_nc_fl, NC_SWF_CARD, 0);
        mlog("Online Profil: net_card.swf + net_rank.swf angefordert (Lader %p)", g_nc_fl);
    }
    int (*fl_ok)(void *, const char *) = (int (*)(void *, const char *))(g_base + 0xc0f9a0);
    int fl = fl_ok(g_nc_fl, NC_SWF_CARD) && fl_ok(g_nc_fl, NC_SWF_RANK);
    if (op_rank_ok(net)) return fl;
    if (!g_rank_ld) {
        g_rank_ld = ((void *(*)(size_t, const char *, int))(g_base + RVA_GAME_ALLOC))(0x40, "ninjaheroes.c", __LINE__);
        if (!g_rank_ld) { mlog("Online Profil: kein Speicher fuer den Datei-Lader"); return -1; }
        ((void (*)(void *))(g_base + RVA_LOADER_CTOR))(g_rank_ld);
        ((void (*)(void *, const char *))(g_base + RVA_LOADER_ADD))(g_rank_ld, "data/network/NetRankParam.xfbin");
        mlog("Online Profil: Rang-Tabelle leer - NetRankParam.xfbin wird geladen");
    }
    if (!fl || !((int (*)(void *))(g_base + RVA_LOADER_READY))(g_rank_ld)) return 0;
    uint8_t *t = *(uint8_t **)(net + NET_RANK_TAB);
    if (!t) ((void (*)(void *))(g_base + RVA_NET_RANK_CREATE))(net);
    else ((void (*)(void *))(g_base + RVA_NET_RANK_LOAD))(t);
    t = *(uint8_t **)(net + NET_RANK_TAB);
    mlog("Online Profil: Rang-Tabelle %p mit %u Eintraegen", (void *)t, t ? *(uint32_t *)(t + 0x20) : 0);
    return op_rank_ok(net) ? 1 : -1;
}
static int op_open_card(uint8_t *card);
static int op_start(void *mgr) {
    if (!mgr) return 0;
    if (((int (*)(void *, int))(g_base + RVA_SCENE_INDEX))(mgr, SCENE_NETCARD_MENU) != -1) {
        mlog("Online Profil: 0x1c1 liegt schon im Szenenstapel");
        return 0;
    }
    void *net = *(void **)(g_base + RVA_NETMGR);
    if (!net) {
        /* v75d: Test v75c "kein Netzwerk-Verwalter" - das Spiel legt ihn erst beim ersten Online-Modus an
           (ccSceneNetwork-Load 0x8a105c bzw. Debug-Netzwerkmenue: 0x83ad30(), Einzelstueck, wird nie freigegeben) */
        ((void (*)(void))(g_base + RVA_NETMGR_CREATE))();
        net = *(void **)(g_base + RVA_NETMGR);
        mlog("Online Profil: Netzwerk-Verwalter angelegt (%p) wie beim ersten Online-Modus", net);
        if (!net) return 0;
    }
    /* v75h: Test v75g ABSTURZ - der Getter 0x83afd0 legt die Karte beim ersten Aufruf an und ruft sofort vt[4] (Film aus
       net_card.swf). Darum Karte erst holen, wenn die Dateien geladen sind; vorhandene Karte nur ansehen (+0x182d20). */
    uint8_t *card = *(uint8_t **)((uint8_t *)net + 0x182d20);
    if (card && (*(int32_t *)(card + 0x288) != 0 || *(int32_t *)(card + 0x50) != 0)) {
        mlog("Online Profil: Karten-Ansicht noch beschaeftigt (Zustand %d, offen %d)", *(int32_t *)(card + 0x288),
             *(int32_t *)(card + 0x50));
        return 0;
    }
    int rk = op_rank_step(net);
    if (rk < 0) return 0;
    if (rk == 0) { /* v75f: Karte erst nach dem Laden oeffnen (op_update) */
        g_op.card = NULL; g_op.mode = 3; g_op.frames = 0; g_op.last = -1;
        g_tf.pushed = 1;
        return 1;
    }
    if (!op_open_card(NULL)) return 0;
    g_tf.pushed = 1;
    return 1;
}
/* v84 (Test v83: "Rang wird im Online Profil nicht korrekt angezeigt" - Lehrling, KP 0 bei 6870 KP): die Karte nimmt
   die KP aus ihren Online-Werten [karte+0xa8]+0x60 (0x62f200 <- Netz-Spielerdaten 0x83c750, offline 0) und rechnet den
   Rang mit 0x845bd0 (NetRankParam, gleiche Tabelle wie NB_RANK_KP) - 0x7c0f0e / 0x7c0653. Ninja-Heroes-KP eintragen. */
static void op_card_kp(uint8_t *card, const char *why) {
    uint8_t *st = NULL;
    int32_t old = 0;
    if (!card || !safe_read(card + 0xa8, &st, 8) || !st || !safe_read(st + 0x60, &old, 4) || old == g_kp) return;
    *(int32_t *)(st + 0x60) = g_kp;
    mlog("Online Profil: KP der Karte %d -> %d (Rang %d, %s)", old, g_kp, nb_rank_of_kp(g_kp), why);
}
static int op_open_card(uint8_t *card) {
    card = ((uint8_t *(*)(void *))(g_base + RVA_NETCARD_GET))(*(void **)(g_base + RVA_NETMGR));
    if (!card) { mlog("Online Profil: keine Karten-Ansicht"); return 0; }
    /* v75e: wie Online-Menue-Start 0x615e89 (Standard-Karte oder Spielstand) */
    uint8_t *cd = g_base + 0x21da000;
    int def = *(int16_t *)(cd + 0x1a) == 0 && *(int16_t *)(cd + 0x1c) == 0x228 && *(int16_t *)(cd + 0x1e) == 0 &&
              cd[0x20] == 0 && *(int32_t *)(cd + 0x24) == -1 && *(uint16_t *)(cd + 0x28) == 0xfff;
    ((void (*)(void *))(g_base + (def ? RVA_NETCARD_DEFAULT : RVA_NETCARD_OWN)))(card);
    void **vt = *(void ***)card;
    ((void (*)(void *))vt[4])(card);
    if (!*(void **)(card + 0x2d8)) mlog("Online Profil: WARNUNG Karten-Film (net_card.swf) fehlt");
    /* v75e: Test v75d "geoeffnet (Zustand 0)" - eigentliches Oeffnen fehlte (Online-Menue 0x616e18: 0x7c2030(karte, 0)) */
    ((void (*)(void *, int))(g_base + RVA_NETCARD_OPEN))(card, 0);
    inv_load();
    op_card_kp(card, "geoeffnet"); /* v84 */
    if (*(int32_t *)(card + 0x288) == 0) {
        mlog("Online Profil: Karte liess sich nicht oeffnen (Zustand 0)");
        return 0;
    }
    if (!*(int32_t *)(card + 0x274)) { /* eigene Karte: noetig fuer C = Bearbeiten (sonst Freund-Anfrage) */
        mlog("Online Profil: Karte nicht als eigene erkannt - als eigene markiert");
        *(int32_t *)(card + 0x274) = 1;
    }
    ((void (*)(void *, int))(g_base + RVA_NETCARD_INPUT))(card, 1);
    g_op.last = -1;
    mlog("Online Profil: %s Kartendaten geladen", def ? "Standard-" : "eigene");
    g_op.card = card; g_op.mode = 1; g_op.frames = 0;
    mlog("Online Profil: Karten-Ansicht %p geoeffnet (Zustand %d), Titel %d/%d", (void *)card,
         *(int32_t *)(card + 0x288), *(int16_t *)(g_base + RVA_CARD_NAME1), *(int16_t *)(g_base + RVA_CARD_NAME2));
    bgm_profil("offen"); /* v82 */
    return 1;
}
/* 0x3 Update jedes Bild, solange die Karten-Ansicht offen ist */
static void op_update(void *mgr) {
    uint8_t *card = g_op.card;
    if (g_op.mode == 3) { /* v75f: NetRankParam laedt */
        int rk = op_rank_step(*(uint8_t **)(g_base + RVA_NETMGR));
        if (rk == 0 && ++g_op.frames < 900) return;
        if (rk <= 0 || !op_open_card(NULL)) {
            mlog("Online Profil: Karte nicht geoeffnet (Rang-Tabelle %s) - zurueck in den Hub", rk ? "Fehler" : "Zeitueberschreitung");
            memset(&g_op, 0, sizeof g_op);
            g_tf.kind = 0;
            tf_back_to_hub();
        }
        return;
    }
    if (!card || g_op.mode != 1) return;
    op_card_kp(card, "Aufbau"); /* v84: falls die Karte ihre Werte neu geladen hat */
    void **vt = *(void ***)card;
    ((void (*)(void *))vt[6])(card);
    g_op.frames++;
    if (*(int32_t *)(card + 0x288) != g_op.last) {
        mlog("Online Profil: Karte Zustand %d -> %d (Bild %d)", g_op.last, *(int32_t *)(card + 0x288), g_op.frames);
        g_op.last = *(int32_t *)(card + 0x288);
    }
    if (((int (*)(void *))(g_base + RVA_NETCARD_ENDED))(card)) {
        mlog("Online Profil: Karten-Ansicht geschlossen nach %d Bildern - Titel %d/%d, zurueck in den Hub", g_op.frames,
             *(int16_t *)(g_base + RVA_CARD_NAME1), *(int16_t *)(g_base + RVA_CARD_NAME2));
        ((void (*)(void *, int))(g_base + RVA_NETCARD_INPUT))(card, 0);
        memset(&g_op, 0, sizeof g_op);
        g_tf.kind = 0;
        tf_back_to_hub();
        return;
    }
    if (*(int32_t *)(card + 0x54) & 1) { /* C = Bearbeiten */
        *(int32_t *)(card + 0x54) = 0;
        ((void (*)(void *, int))(g_base + RVA_NETCARD_INPUT))(card, 0);
        *(uint8_t **)(g_base + RVA_NETCARD_EDITREF) = card;
        ((void (*)(void *, int))(g_base + RVA_SCENE_CHANGE))(mgr, SCENE_NETCARD_MENU);
        g_op.mode = 2;
        mlog("Online Profil: Bearbeiten (PUSH 0x%03x)", SCENE_NETCARD_MENU);
    }
}
/* 0x3 Betreten nach dem Bearbeiten (POP von 0x1c1): zurueck in die Karten-Ansicht */
static void op_after(void) {
    mlog("Online Profil: Bearbeiten zu - Titel %d/%d, zurueck zur Karte", *(int16_t *)(g_base + RVA_CARD_NAME1),
         *(int16_t *)(g_base + RVA_CARD_NAME2));
    if (!g_op.card) { g_tf.kind = 0; tf_back_to_hub(); return; }
    ((void (*)(void *, int))(g_base + RVA_NETCARD_INPUT))(g_op.card, 1);
    g_op.mode = 1;
    bgm_profil("nach Bearbeiten"); /* v82: falls das Bearbeiten eigene Musik gestartet hat */
}
/* v72c: Auswahl-Oberflaeche (charsel.swf) haengt an BattleModeSelectScene+0x140. 0x176-Load blendet Seite 2 nur ab,
   wenn sie schon existiert (sonst Neuanlage mit beiden Seiten = Spieler 2 muss waehlen). Darum vorher selbst anlegen
   wie die 1-Spieler-Auswahl 0x897db0 (0x878280, 0x74a1f0(ui,0,1,0,0), 0x750360(ui,0,0), 0x750210(ui,0)) und nach der
   Rueckkehr wieder loeschen (Test v72b: Absturz im Hub exe+79c061 ueber eine Flash-Rueckmeldung, [0x21d7608] leer). */
static uint8_t *tf_bms_obj(void) {
    void *store = *(void **)(g_base + RVA_PROP_STORE);
    uint8_t *node = store ? ((PropLookupFn)(g_base + RVA_PROP_LOOKUP))(store, "BattleModeSelectScene") : NULL;
    uint8_t *ref = NULL, *obj = NULL;
    if (!node || !safe_read(node + 8, &ref, 8) || !ref || !safe_read(ref + 0x10, &obj, 8)) return NULL;
    return obj;
}
static int g_tf_ui_mine;
static void tf_ui_prepare(void) {
    uint8_t *bms = tf_bms_obj(), *ui = NULL;
    if (!bms) { mlog("Team-Formation: BattleModeSelectScene fehlt"); return; }
    safe_read(bms + 0x140, &ui, 8);
    if (ui) { mlog("Team-Formation: Auswahl-Oberflaeche existiert schon (%p)", ui); return; }
    ui = ((uint8_t *(*)(void *))(g_base + 0x878280))(bms);
    if (!ui) { mlog("Team-Formation: Auswahl-Oberflaeche nicht angelegt"); return; }
    /* v72d: genau wie der 0x176-Load selbst (0x88c11c..0x88c199, beide Seiten anlegen); Test v72c: mit (0,1,0,0)
       fehlte Seite 2 (ui+0x468) und der Modus-2-Zweig (0x751af0(ui,1)) stuerzte ab. Load sieht die Oberflaeche dann als
       vorhanden an und schaltet Seite 2 per Modus 2 ab. */
    ((void (*)(void *, int, int, int, int))(g_base + 0x74a1f0))(ui, 0, 1, 1, 1);
    ((void (*)(void *, int, int))(g_base + 0x750360))(ui, 0, 0);
    ((void (*)(void *, int))(g_base + 0x7501a0))(ui, 1);
    ((void (*)(void *, int))(g_base + 0x750210))(ui, 0);
    ((void (*)(void *, int))(g_base + 0x750210))(ui, 1);
    ((void (*)(void *, int, int))(g_base + 0x750230))(ui, 1, 0);
    uint8_t *side1 = NULL;
    safe_read(ui + 0x468, &side1, 8);
    g_tf_ui_mine = 1;
    mlog("Team-Formation: Auswahl-Oberflaeche angelegt (%p, Seite 2 %p)", ui, side1);
}
static void tf_ui_free(void) {
    uint8_t *bms = tf_bms_obj(), *ui = NULL;
    if (!bms || !safe_read(bms + 0x140, &ui, 8) || !ui) return;
    void **vt = *(void ***)ui;
    ((void (*)(void *, int))vt[0])(ui, 1);
    *(void **)(bms + 0x140) = NULL;
    mlog("Team-Formation: Auswahl-Oberflaeche geloescht (%s)", g_tf_ui_mine ? "eigene" : "vorhandene");
    g_tf_ui_mine = 0;
}
/* v72f: Nutzer (Bildschirm v72e: rechts COM-Sasuke): rechte Seite ausblenden. 0x176 ist ein Duell-Bildschirm,
   Modus 2 = gegen COM (Spieler 1 waehlt danach auch Seite 2). Darum:
   - Flash: alle *_2p-Elemente von _root.all_nut unsichtbar (charsel.gfx Sprite 342), jedes Bild;
   - 3D-Modell: Seite 2 (ccUiCharacterSelect3DModel+0x40) abgekoppelt - alle Zugriffe pruefen auf NULL
     (Schleifen 0x7201c7/0x72032f/0x720b7c/0x720cfa/0x7211fd/0x72243c, Einzelzugriffe 0x7224d0 usw.); danach zurueck;
   - Select-Update 0x88c5c0 (Vorschalthaken): sobald Seite 1 fertig ist (0x74c620(ui,0,0), wie 0x88c61e), direkt
     Zustand 9 Decide (wie 0x88c63d: ui+0x54 = 1, [+0x54] = 9, [+0x64] = 1) statt Wechsel auf Seite 2. */
static const char *const TF_HIDE_2P[] = {"mc_conf_2p", "mc_cos_sel_2p", "mc_char_sel_2p", "mc_sprt_2p",
                                         "mc_name_2p", "mc_ope_cstm_2p", "mc_2p_in", "mc_custom_2p"};
static uint8_t *g_tf_side1, *g_tf_model;
static uint8_t *tf_prop_obj(const char *prop) {
    void *store = *(void **)(g_base + RVA_PROP_STORE);
    uint8_t *node = store ? ((PropLookupFn)(g_base + RVA_PROP_LOOKUP))(store, prop) : NULL;
    uint8_t *ref = NULL, *obj = NULL;
    if (!node || !safe_read(node + 8, &ref, 8) || !ref || !safe_read(ref + 0x10, &obj, 8)) return NULL;
    return obj;
}
static void tf_side1_detach(void) {
    uint8_t *m = tf_prop_obj("ccUiCharacterSelect3DModel"), *s1 = NULL;
    if (!m || g_tf_side1 || !safe_read(m + 0x40, &s1, 8) || !s1) return;
    g_tf_model = m; g_tf_side1 = s1;
    *(uint8_t **)(m + 0x40) = NULL;
    mlog("Team-Formation: 3D-Modell Seite 2 abgekoppelt (%p)", s1);
}
static void tf_side1_restore(void) {
    if (!g_tf_side1) return;
    if (g_tf_model && !*(uint8_t **)(g_tf_model + 0x40)) *(uint8_t **)(g_tf_model + 0x40) = g_tf_side1;
    mlog("Team-Formation: 3D-Modell Seite 2 wieder angekoppelt");
    g_tf_side1 = NULL; g_tf_model = NULL;
}
static int g_tf_sel_frames, g_tf_model_on; /* v79 */
int nh_tf_select(uint8_t *st, void *a2, void *a3, void *ret) {
    (void)a2; (void)a3; (void)ret;
    if (g_nh_stage != NH_TEAM || !st) return 0;
    uint8_t *bms = tf_bms_obj(), *ui = NULL;
    if (!bms || !safe_read(bms + 0x140, &ui, 8) || !ui) return 0;
    for (size_t k = 0; k < sizeof TF_HIDE_2P / sizeof TF_HIDE_2P[0]; k++) {
        char obj[64];
        snprintf(obj, sizeof obj, "_root.all_nut.%s", TF_HIDE_2P[k]);
        GfxVal v;
        gv_bool(&v, 0);
        ((void (*)(void *, const char *, const char *, const char *, void *))(g_base + RVA_UI_SET))(ui, "charsel", obj, "visible", &v);
    }
    if (!g_tf_sel_frames++) mlog("Team-Formation: Seite 2 (Flash) ausgeblendet");
    /* v72h: Modus 1 schaltet im Load das 3D-Modell Seite 1 nicht ein (nur Zweig 2/5: 0x88c23e 0x7224d0(m,0,2))
       - Test v72g: schwarzer Hintergrund, keine Figur links.
       v79 Nutzer (Test v78): "manchmal ist der Charakter nicht zu sehen". Log: "3D-Modell Seite 1 an" kam NIE - im
       1. Bild gab es das Modell-Objekt noch nicht, v72h versuchte es nur einmal. 0x7224d0 tut nichts, solange
       Seite 0 ([m+0x38]) fehlt. Jetzt jedes Bild versuchen, bis m und [m+0x38] stehen (dann einmal). */
    if (!g_tf_model_on) {
        uint8_t *m = tf_prop_obj("ccUiCharacterSelect3DModel"), *s0 = NULL;
        if (m && safe_read(m + 0x38, &s0, 8) && s0) {
            ((void (*)(void *, int, int))(g_base + 0x7224d0))(m, 0, 2);
            g_tf_model_on = 1;
            mlog("Team-Formation: 3D-Modell Seite 1 an (Auswahl-Bild %d)", g_tf_sel_frames);
        } else if (g_tf_sel_frames == 600) mlog("Team-Formation: 3D-Modell fehlt nach 600 Bildern (m %p)", m);
    }
    tf_side1_detach();
    if (((int (*)(void *, int, int))(g_base + 0x74c620))(ui, 0, 0)) {
        *(int32_t *)(ui + 0x54) = 1;
        *(int32_t *)(st + 0x54) = 9;
        *(int32_t *)(st + 0x64) = 1;
        mlog("Team-Formation: Seite 1 fertig - direkt Bestaetigen (ohne COM-Seite)");
        return 1;
    }
    return 0;
}
/* v73c: Auswahl-Hintergrund fuer die Team-Formation (Test v73b: schwarz, Log "Auswahl-Hintergrund nicht gefunden").
   Die Eigenschaft "BattleModeSelectBg" gibt es im Hub nicht mehr (nach dem ersten Kampf weg). Anlegen wie 0x3-Betreten
   0x877f60..0x8780bd: 0x60 Byte, Ctor 0x719d60(obj, "ccUiBattleModeSelectBg::Ctrl", 0x3c, [0x1b7787c],
   "...::Draw", 0x57, [0x1b7787c]); Verweis Vtable 0x1773478 mit +8 = 0 (besitzt NICHT), Halter 0x17731a0.
   Nach der Auswahl: Eigenschaft entfernen, Objekt selbst loeschen (vt[0](obj, 1)). */
#define RVA_BG_CTOR      0x719d60
#define RVA_BG_PRIO      0x1b7787c
#define RVA_VT_BG_REF    0x1773478
static uint8_t *g_tf_bg;
static int g_tf_bg_owner = 0x4e42;
static void tf_bg_create(void) {
    void *store = *(void **)(g_base + RVA_PROP_STORE);
    if (!store) return;
    uint8_t *node = ((PropLookupFn)(g_base + RVA_PROP_LOOKUP))(store, "BattleModeSelectBg"), *h0 = NULL;
    if (node && safe_read(node + 8, &h0, 8) && h0) { nh_show_charsel_bg(); return; } /* vorhanden: nativ */
    AllocFn alloc = (AllocFn)(g_base + RVA_GAME_ALLOC);
    uint8_t *bg = alloc(0x60, "ninjaheroes.c", __LINE__);
    uint8_t *ref = alloc(0x18, "ninjaheroes.c", __LINE__);
    uint8_t *holder = alloc(0x10, "ninjaheroes.c", __LINE__);
    if (!bg || !ref || !holder) { mlog("Team-Formation: Speicher fuer Hintergrund fehlt"); return; }
    int prio = *(int *)(g_base + RVA_BG_PRIO);
    ((void *(*)(void *, const char *, int, int, const char *, int, int))(g_base + RVA_BG_CTOR))(
        bg, "ccUiBattleModeSelectBg::Ctrl", 0x3c, prio, "ccUiBattleModeSelectBg::Draw", 0x57, prio);
    void *vt_ref = g_base + RVA_VT_BG_REF, *vt_holder = g_base + RVA_VT_PROP_HOLDER;
    memset(ref, 0, 0x18);
    memcpy(ref, &vt_ref, 8); memcpy(ref + 0x10, &bg, 8);
    memcpy(holder, &vt_holder, 8); memcpy(holder + 8, &ref, 8);
    struct { uint32_t hash; uint32_t pad; void *holder; } pair = {((HashFn)(g_base + RVA_NAME_HASH))("BattleModeSelectBg"), 0, holder};
    uint8_t out[0x20];
    ((PropInsertFn)(g_base + RVA_PROP_INSERT))(store, out, &pair);
    g_tf_bg = bg;
    mlog("Team-Formation: Auswahl-Hintergrund neu angelegt (%p)", bg);
    nh_show_charsel_bg();
}
static void tf_bg_free(void) {
    if (!g_tf_bg) return;
    void *store = *(void **)(g_base + RVA_PROP_STORE);
    if (store) ((PropRemoveFn)(g_base + RVA_PROP_REMOVE))(store, &g_tf_bg_owner, "BattleModeSelectBg");
    void **vt = *(void ***)g_tf_bg;
    ((void (*)(void *, int))vt[0])(g_tf_bg, 1);
    g_tf_bg = NULL;
    mlog("Team-Formation: Auswahl-Hintergrund geloescht (eigener)");
}
static void tf_cleanup(void) {
    tf_side1_restore();
    g_tf_sel_frames = 0; g_tf_model_on = 0;
    tf_ui_free();
    nh_restore_roster();
    nb_props_remove();
    nh_set_ui_visible("BattleModeSelectBg", 0);
    nh_set_ui_visible("ccUiCharacterSelect3DModel", 0);
    tf_bg_free(); /* v73c */
}
static void tf_abort(void) {
    if (!g_tf.pending && !g_tf.pushed) return;
    mlog("Team-Formation/Online Profil: Abbruch ohne Rueckkehr ueber 0x3 - aufgeraeumt");
    if (g_tf.kind == 0) tf_cleanup();
    else if (g_op.card) {
        ((void (*)(void *, int))(g_base + RVA_NETCARD_INPUT))(g_op.card, 0);
        memset(&g_op, 0, sizeof g_op);
    }
    memset(&g_tf, 0, sizeof g_tf);
}
/* 0x3 Update: Auswahl anfordern (1 = Auftrag gestellt) */
static int tf_start(void *mgr) {
    if (!mgr) return 0;
    if (((int (*)(void *, int))(g_base + RVA_SCENE_INDEX))(mgr, SCENE_FB_CHARSEL) != -1) {
        mlog("Team-Formation: 0x176 liegt schon im Szenenstapel");
        return 0;
    }
    inv_load();
    if (!tf_install_roster()) return 0;
    if (!nh_prop_create()) { nh_restore_roster(); return 0; }
    /* v72g: Modus 1 (lokal 2 Spieler, keine Sonderbehandlung in 0x176): Modus 2 "gegen COM" springt bei vorhandener
       Oberflaeche sofort auf Seite 2 (Load 0x88c1cd = gleiche Aufrufe wie der Wechsel 0x88c699) - Test v72f: Nutzer
       steuerte die rechte Seite. Sonderwerte in 0x176 nur 2/3/5. Seite 2 bleibt ausgeblendet (nh_tf_select). */
    /* v73: +0x594 = 0 wie Freier Kampf - Typ 1/2/16/17 loescht in der Auswahl-UI beide Hilfsplaetze (0x7457f0:
       0x94caf0 auf Team +0xa0/+0x110), Test v72h: "man kann keine Hilfscharaktere aussuchen" */
    for (int k = 0; k < 2; k++) {
        *(int32_t *)(g_nh_param[k] + 0x594) = 0;
        *(int32_t *)(g_nh_param[k] + 0x598) = 1;
        /* v73c: +0x59c = 1 behaelt die Hilfsplaetze (0x7457f0: nur Typ nicht 1/2/16/17 UND +0xac == 1; sonst
           0x94caf0 auf beide) - Test v73b: wieder "Plaetze 25/3, 0/0, 0/0" */
        *(int32_t *)(g_nh_param[k] + 0x59c) = 1;
    }
    tf_bg_create(); /* v73c statt nh_show_charsel_bg */
    nh_set_ui_visible("ccUiCharacterSelect3DModel", 1);
    tf_ui_prepare(); /* v72c */
    void **vt = *(void ***)mgr;
    ((void (*)(void *))vt[1])(mgr);
    ((void (*)(void *))(g_base + RVA_SCENE_REQ_CLEAR))(mgr);
    uint8_t *prm = ((AllocFn)(g_base + RVA_GAME_ALLOC))(0x48, "ninjaheroes.c", __LINE__), *req = NULL;
    if (prm) {
        memset(prm, 0, 0x48);
        ((void (*)(void *))(g_base + RVA_SPARAM_CTOR))(prm);
        void *pvt = g_base + RVA_VT_SCENE_PARAM;
        memcpy(prm, &pvt, 8);
        *(int32_t *)(prm + 0x18) = -1;
        req = ((uint8_t *(*)(size_t, void *, int, const char *, int))(g_base + RVA_SCENE_REQ_ALLOC))(
            0x30, *(void **)((uint8_t *)mgr + 8), *((uint8_t *)mgr + 0x10), "ninjaheroes.c", __LINE__);
        if (req) {
            ((void (*)(void *))(g_base + RVA_SCENE_REQ_CTOR))(req);
            *(uint8_t **)((uint8_t *)mgr + 0x48) = req;
            ((void (*)(void *, int, void *, int))(g_base + RVA_SCENE_REQ_PARAM))(req, SCENE_FB_CHARSEL, prm, 0);
        }
    }
    ((void (*)(void *))vt[2])(mgr);
    if (!req) { mlog("Team-Formation: Szenen-Auftrag nicht angelegt"); tf_cleanup(); return 0; }
    g_tf.pushed = 1;
    mlog("Team-Formation: Auswahl angefordert (PUSH 0x%03x), Team bisher %d/%d/%d", SCENE_FB_CHARSEL, g_team_id[0],
         g_team_id[1], g_team_id[2]);
    return 1;
}
/* v79 (Nutzer: "Kostuem im Hub/Kampf falsch"; Log v78: Kostuem-Feld +4 immer 0): die Auswahl merkt sich die Wahl
   zusaetzlich als Kuerzel+Kostuem-Texte - Seite 0 = [ui+0x460], Vektor <char*> +0x18/+0x20 (0x74df44 push), Zeiger +0x3f0/
   +0x3f4/+0x3f8 Seite/Platz/Kostuem. Text -> Datensatz wie 0x74de82: 0x8683c0([[0x21d7490]+0x130], text, aus[0x40]) ->
   +4 Figur, +8 Kostuem (playerSettingParam, dieselbe Zaehlung wie die Hub-Szenen nh_hub_<code>_<k>). Ist das Feld +4
   leer, der Text aber ein Kostuem derselben Figur, gilt der Text. Alles wird geloggt (Fehlersuche im Test). */
#define RVA_CODE_RECORD 0x8683c0
static int tf_side_codes(const int id[3], int cos[3]) {
    uint8_t *bms = tf_bms_obj(), *ui = NULL, *side = NULL, **b = NULL, **e = NULL, *gm = NULL, *tbl = NULL;
    if (!bms || !safe_read(bms + 0x140, &ui, 8) || !ui || !safe_read(ui + 0x460, &side, 8) || !side) {
        mlog("Team-Formation: Auswahl-Seite nicht lesbar (Kostuem nur aus dem Platz)");
        return 0;
    }
    int32_t cur[3] = {-1, -1, -1};
    safe_read(side + 0x3f0, cur, sizeof cur);
    if (!safe_read(side + 0x18, &b, 8) || !safe_read(side + 0x20, &e, 8) || !b || e < b || e - b > 8) {
        mlog("Team-Formation: Wahl-Liste der Seite nicht lesbar (Zeiger Seite %d Platz %d Kostuem %d)", cur[0], cur[1], cur[2]);
        return 0;
    }
    if (safe_read(g_base + 0x21d7490, &gm, 8) && gm) safe_read(gm + 0x130, &tbl, 8);
    int n = (int)(e - b), fixed = 0, used[3] = {0, 0, 0};
    mlog("Team-Formation: %d Wahl-Texte, Zeiger Seite %d Platz %d Kostuem %d", n, cur[0], cur[1], cur[2]);
    { /* v80: Anpassungs-Schritt der Auswahl (+0x404 Zeiger, +0x428/+0x42c an, +0x444.. je Mitglied; -1 = keine) */
        int32_t cz[4] = {-9, -9, -9, -9}, cm[3] = {-9, -9, -9};
        safe_read(side + 0x404, &cz[0], 4); safe_read(side + 0x428, &cz[1], 4); safe_read(side + 0x42c, &cz[2], 4);
        safe_read(side + 0x444, cm, sizeof cm);
        mlog("Team-Formation: Anpassung Zeiger %d (an %d/%d), je Mitglied %d/%d/%d", cz[0], cz[1], cz[2], cm[0], cm[1], cm[2]);
    }
    for (int j = 0; j < n; j++) {
        const char *code = NULL;
        char c[16] = "";
        if (!safe_read(b + j, &code, 8) || !code) continue;
        for (int q = 0; q < 15 && safe_read(code + q, &c[q], 1) && c[q]; q++) {}
        c[15] = 0;
        uint8_t rec[0x40] __attribute__((aligned(16)));
        memset(rec, 0, sizeof rec);
        int ok = tbl && c[0] && ((int (*)(void *, const char *, void *))(g_base + RVA_CODE_RECORD))(tbl, c, rec);
        int rc = ok ? *(int32_t *)(rec + 4) : -1, rcos = ok ? *(int32_t *)(rec + 8) : -1;
        int k = -1;
        for (int t = 0; t < 3 && k < 0; t++) if (!used[t] && id[t] == rc) k = t;
        if (k >= 0) used[k] = 1;
        mlog("Team-Formation: Wahl %d '%s' -> Figur %d Kostuem %d (Platz %d: %d/%d)", j, c, rc, rcos, k,
             k >= 0 ? id[k] : 0, k >= 0 ? cos[k] : 0);
        if (k >= 0 && rcos > 0 && rcos < 64 && cos[k] == 0) { cos[k] = rcos; fixed++; }
    }
    if (fixed) mlog("Team-Formation: %d Kostuem(e) aus den Wahl-Texten uebernommen", fixed);
    return fixed;
}
/* 0x3 Betreten nach der Auswahl (POP von 0x176) */
static void tf_after(uint8_t *param) {
    int decided = 0, id[3] = {0}, cos[3] = {0};
    if (param) safe_read(param + 0x1c, &decided, 4); /* v72c: 0x88dc4f schreibt rsp+0x3c, Parameter liegt bei rsp+0x20 */
    uint8_t *bp = g_nh_param[0];
    uint8_t raw[3][TEAM_SLOT];
    int raw_ok[3] = {0, 0, 0};
    for (int k = 0; k < 3 && bp; k++) {
        safe_read(bp + 0xF0 + k * 0x70, &id[k], 4); safe_read(bp + 0xF0 + k * 0x70 + 4, &cos[k], 4);
        raw_ok[k] = safe_read(bp + 0xF0 + k * TEAM_SLOT, raw[k], TEAM_SLOT); /* v74: vor tf_cleanup (gibt bp frei) */
    }
    mlog("Team-Formation: Auswahl zu (%s) - Plaetze %d/%d, %d/%d, %d/%d", decided == 1 ? "bestaetigt" : "abgebrochen",
         id[0], cos[0], id[1], cos[1], id[2], cos[2]);
    if (decided == 1) {
        tf_side_codes(id, cos); /* v79: vor tf_cleanup (loescht die Oberflaeche) */
        uint8_t tail[0x100];    /* v79-Diagnose: Rest der Seite (0xd5870 kopiert 0x250 Byte; Anpassungen?) */
        if (bp && safe_read(bp + 0xF0 + 3 * TEAM_SLOT, tail, sizeof tail)) {
            char hx[2 * sizeof tail + 1];
            for (size_t q = 0; q < sizeof tail; q++) sprintf(hx + 2 * q, "%02x", tail[q]);
            mlog("Team-Formation: Seite 1 Rest (+0x150) %s", hx);
        }
    }
    tf_cleanup();
    if (decided == 1 && id[0] > 0 && tf_chara_awake(id[0])) {
        for (int k = 0; k < 3; k++) {
            int ok = id[k] > 0 && tf_chara_awake(id[k]) && cos[k] >= 0 && cos[k] < 64;
            g_team_id[k] = ok ? id[k] : 0;
            g_team_cos[k] = ok ? cos[k] : 0;
            int had = g_team_raw_ok[k] && *(int32_t *)g_team_raw[k] == id[k] && *(int32_t *)(g_team_raw[k] + 4) == *(int32_t *)(raw[k] + 4);
            int old_color = had ? *(int32_t *)(g_team_raw[k] + TEAM_COLOR) : 0;
            g_team_raw_ok[k] = ok && raw_ok[k]; /* v74 */
            if (g_team_raw_ok[k]) {
                /* v89 (Nutzer: "nach einem Neustart wird Farbe nicht gespeichert"; Log v84: Start Farbe 1, nach der
                   Team-Formation 0): die Auswahl beginnt immer mit Grundfarbe - gleiche Figur + Kostuem auf demselben Platz
                   und Grundfarbe gemeldet -> bisherige Farbe behalten */
                if (had && old_color > 0 && old_color <= 3 && *(int32_t *)(raw[k] + TEAM_COLOR) == 0) {
                    *(int32_t *)(raw[k] + TEAM_COLOR) = old_color;
                    mlog("Team-Formation: Platz %d gleiche Figur %d - Farbe %d behalten (Auswahl meldete Grundfarbe)", k, id[k], old_color);
                }
                memcpy(g_team_raw[k], raw[k], TEAM_SLOT);
                char hx[2 * TEAM_SLOT + 1];
                for (int b = 0; b < TEAM_SLOT; b++) sprintf(hx + 2 * b, "%02x", g_team_raw[k][b]);
                mlog("Team-Formation: Platz %d roh %s", k, hx);
            }
        }
        inv_save();
        int kid = 0; /* v74: jede Figur mit Hub-Szene (Kinder + Erwachsene) */
        for (int i = 0; i < NH_HUB_CHAR_N; i++) kid |= nh_hub_chars[i].id == id[0];
        if (kid) {
            nh_save_choice(id[0], g_team_cos[0]);
            nh_pick_hub_demo(id[0], g_team_cos[0]);
            mlog("Team-Formation: Anfuehrer %d (Kostuem %d) ist jetzt die Hub-Figur (%s)", id[0], g_team_cos[0], g_hub_demo);
        } else {
            mlog("Team-Formation: Anfuehrer %d hat noch keine Hub-Szene - Hub-Figur bleibt %s", id[0], g_hub_code);
        }
    } else if (decided == 1) {
        mlog("Team-Formation: ungueltiger Anfuehrer %d - Team unveraendert", id[0]);
    }
    tf_back_to_hub();
}
/* jedes Freilauf-Bild (nicht im Laden-Gespraech): 0 = nichts, 1 = Ja/Nein offen bzw. Kampf beginnt (Figur steht) */
static int nb_step(void) {
    int a = sh_a_pressed(), edge = a && !g_nb.prev_a;
    g_nb.prev_a = a;
    switch (g_nb.state) {
    case NB_IDLE: {
        if (!edge || g_area != AREA_KONOHA || g_st.obj || g_it.state || !g_fl.active) return 0;
        int best = -1;
        float bd = NB_TALK_R * NB_TALK_R, want = 0.0f;
        for (int s = 0; s < NB_MAX; s++) { /* v64: naechster stehender Herausforderer vor dem Spieler */
            const NbSlot *b = &g_nbs[s];
            if (b->st != NBS_STAND) continue;
            float dx = b->cx - g_fl.x, dy = b->cy - g_fl.y, d2 = dx * dx + dy * dy;
            if (d2 > bd || fabsf(g_fl.z - b->cz) > 150.0f) continue;
            float w = atan2f(dy, dx) * 180.0f / FL_PI;
            if (fabsf(fl_angdiff(w, g_fl.yaw)) > NB_TALK_ANG) continue;
            best = s; bd = d2; want = w;
        }
        if (best < 0) return 0;
        NbSlot *b = &g_nbs[best];
        if (g_fl.moving) { fl_anim(0); g_fl.moving = 0; }
        g_fl.yaw = fl_angdiff(want, 0.0f); /* einander zuwenden */
        b->cyaw = fl_angdiff(want + 180.0f, 0.0f);
        ((void (*)(const char *, float, float, float, int, int))(g_base + RVA_CAST_DIR))(g_hub_code, 0, 0, g_fl.yaw, 0, 0);
        ((void (*)(const char *, float, float, float, int, int))(g_base + RVA_CAST_DIR))(b->code, 0, 0, b->cyaw, 0, 0);
        /* Kampfdaten wie bisher in g_nb (Kampf, Kampfvorgaben, Kampf-Anzeige) */
        g_nb.slot = best; g_nb.pick = b->pick; g_nb.name = b->name; g_nb.rank = b->rank; g_nb.kp = b->kp;
        g_nb.eat = b->eat; g_nb.eat_done = 0;
        g_nb.cx = b->cx; g_nb.cy = b->cy; g_nb.cz = b->cz; g_nb.cyaw = b->cyaw;
        snprintf(g_nb.code, sizeof g_nb.code, "%s", b->code);
        nh_msg_scope(NH_MSG_BATTLE); /* vor dem Anlegen: 0x813160 holt die Texte sofort */
        g_nb.dlg = nh_dialog_open(NB_MSG_ASK);
        if (!g_nb.dlg) { nh_msg_scope(0); mlog("Ninja Battle: Ja/Nein-Fenster nicht angelegt"); return 0; }
        g_nb.state = NB_ASK;
        mlog("Ninja Battle: Platz %d - %s '%s' (Rang %d, %d KP) angesprochen bei (%.0f, %.0f), Abstand %.0f - "
             "\"Herausforderung annehmen?\"", best + 1, nb_pool[b->pick - 1].name, nh_names[b->name], b->rank, b->kp,
             g_fl.x, g_fl.y, sqrtf(bd));
        return 1;
    }
    case NB_ASK: {
        if (*(int32_t *)(g_nb.dlg + 0x1d4) != 3) return 1; /* Fenster offen */
        int r = *(int32_t *)(g_nb.dlg + 0x1d0);
        nh_dialog_free(g_nb.dlg);
        g_nb.dlg = NULL;
        nh_msg_scope(0);
        if (r != 0) {
            g_nb.state = NB_IDLE;
            mlog("Ninja Battle: Herausforderung abgelehnt (%d = %s)", r, r == 1 ? "Nein" : "Zurueck");
            return 1;
        }
        nb_go();
        return 1;
    }
    default:
        return 1;
    }
}
/* v62: Ninja-Werkzeuge im Ninja Battle (Test v61: Kampf zeigte das Standard-Set).
   Kampf-Palette 0x72faa0 und Kampfbeginn 0x950a10 lesen je Team (Satz ab +0xF0, Team 2 +0x250) Item-Kennung +0x2ac[4]
   (= 0x127c020-CRC der Item-Kennung, Schluessel der Item-Tabelle 0xae7230) und Anzahl +0x2bc[4]; sind alle vier -1, nimmt
   0x950a10 das gespeicherte Standard-Set (0x59b340). Connections-Werkzeuge laden sich ueber eine Leiste wieder auf
   (Item-Satz [0x21d74c8]+0x18+Team*0x90, je Platz 8 Byte: +0xc Leiste 0..100, +0x10 Aufladetempo):
     0x94c400 Leiste auf 0 = Benutzen (nur aus 0xa35f20), 0x94b7c0 Leiste auf 100, 0x94ac10 Aufladen.
   Nutzer-Entscheidung: jede Benutzung zieht 1 ab; ist die Anzahl verbraucht, bleibt der Platz leer (laedt nicht mehr). */
#define RVA_BTL_ITEM_SET    0x21d74c8
#define RVA_ITEM_LOOKUP     0xae7230
#define RVA_ITEM_GAUGE_ADD  0x94ac10
#define RVA_ITEM_GAUGE_FULL 0x94b7c0
#define RVA_ITEM_GAUGE_ZERO 0x94c400
#define NB_ITEM_IDS         0x2ac
#define NB_ITEM_NUM         0x2bc
#define NB_ITEM_NONE        (-2) /* leere Palette: nicht -1, sonst Standard-Set; Platz bleibt gesperrt */
static const uint8_t ORIG_GAUGE_ADD[5] = {0x48, 0x89, 0x5c, 0x24, 0x08};
static const uint8_t ORIG_GAUGE_FULL[11] = {0x48, 0x63, 0xc2, 0xc7, 0x44, 0xc1, 0x0c, 0x00, 0x00, 0xc8, 0x42};
static const uint8_t ORIG_GAUGE_ZERO[11] = {0x48, 0x63, 0xc2, 0xc7, 0x44, 0xc1, 0x0c, 0x00, 0x00, 0x00, 0x00};
static struct { int active, empty, inv[NG_PAL], left[NG_PAL], used[NG_PAL], oinv[NG_PAL], oleft[NG_PAL], oused[NG_PAL]; }
    g_nbi; /* je Connections-Platz; o* = Herausforderer (v69: eigene Zufalls-Palette, Anzahl nach Rang) */
#define NB_ITEM_IDS2 (NB_ITEM_IDS + 0x250) /* Team 2: Satz +0x340 statt +0xF0 */
#define NB_ITEM_NUM2 (NB_ITEM_NUM + 0x250)
static int g_stk_dirty;
/* v63 (Test v62: Bombenkugel "links" lag unten): Palette (S4-Flash) 0 oben, 1 unten, 2 links, 3 rechts ->
   Connections-Kampf (Tasten 1-4) 0 oben, 1 links, 2 unten, 3 rechts */
static const int NBI_SLOT[NG_PAL] = {0, 2, 1, 3};
static int g_nbi_hooked;
static uint8_t *nbi_rec0(void) {
    uint8_t *m = *(uint8_t **)(g_base + RVA_BTL_ITEM_SET);
    return m ? m + 0x18 : NULL;
}
static int nbi_mine(uint8_t *rec, int slot) {
    return g_nbi.active && rec && slot >= 0 && slot < NG_PAL && rec == nbi_rec0();
}
/* v69: Herausforderer (Item-Satz Team 2 = +0x18 + 0x90) */
static int nbi_opp(uint8_t *rec, int slot) {
    uint8_t *r0 = nbi_rec0();
    return g_nbi.active && rec && r0 && slot >= 0 && slot < NG_PAL && rec == r0 + 0x90 && g_nbi.oinv[slot] >= 0;
}
static int nbi_blocked(uint8_t *rec, int slot) {
    return (nbi_mine(rec, slot) && g_nbi.left[slot] <= 0) || (nbi_opp(rec, slot) && g_nbi.oleft[slot] <= 0);
}
static void nbi_empty_gauge(uint8_t *rec, int slot) { float z = 0.0f; memcpy(rec + slot * 8 + 0xc, &z, 4); }
/* Vorschalthaken 0x94ac10 (Aufladen) / 0x94b7c0 (auf 100): gesperrter Platz bleibt leer */
int nh_item_gauge_add(uint8_t *rec, int slot) {
    if (!nbi_blocked(rec, slot)) return 0;
    nbi_empty_gauge(rec, slot);
    return 1;
}
int nh_item_gauge_full(uint8_t *rec, int slot) {
    if (!nbi_blocked(rec, slot)) return 0;
    nbi_empty_gauge(rec, slot);
    return 1;
}
/* Vorschalthaken 0x94c400 (Benutzen): 0xa35f20 ruft es fuer einen Einsatz evtl. mehrmals -> nur volle Leiste zaehlt */
int nh_item_gauge_zero(uint8_t *rec, int slot) {
    float g;
    if (nbi_opp(rec, slot)) { /* v69 Herausforderer */
        memcpy(&g, rec + slot * 8 + 0xc, 4);
        if (g > 0.0f && g_nbi.oleft[slot] > 0) {
            g_nbi.oused[slot]++; g_nbi.oleft[slot]--; g_stk_dirty = 1;
            mlog("Ninja-Werkzeuge: Herausforderer Platz %d %s benutzt - noch %d", slot, NH_ITEMS[g_nbi.oinv[slot]].id,
                 g_nbi.oleft[slot]);
        }
        return 0;
    }
    if (!nbi_mine(rec, slot) || g_nbi.inv[slot] < 0) return 0;
    memcpy(&g, rec + slot * 8 + 0xc, 4);
    if (g > 0.0f) {
        g_nbi.used[slot]++;
        g_nbi.left[slot]--;
        g_stk_dirty = 1; /* v69 Anzahl-Anzeige */
        mlog("Ninja-Werkzeuge: Platz %d %s benutzt (Leiste %.0f) - noch %d", slot, NH_ITEMS[g_nbi.inv[slot]].id, g,
             g_nbi.left[slot] > 0 ? g_nbi.left[slot] : 0);
    }
    return 0;
}
/* Kampfbeginn: Palette (g_pal) mit Besitz-Anzahl in beide Kampf-Eigenschaften */
static void nbi_setup(uint8_t *p) {
    int32_t ids[NG_PAL], num[NG_PAL];
    uint8_t *gm = *(uint8_t **)(g_base + 0x21d7490);
    void *imgr = NULL;
    memset(&g_nbi, 0, sizeof g_nbi);
    if (!g_nbi_hooked) { mlog("Ninja-Werkzeuge: Haken fehlen - Kampf mit Standard-Set"); return; }
    if (gm) safe_read(gm + 0xd8, &imgr, 8);
    int any = 0;
    for (int c = 0; c < NG_PAL; c++) { ids[c] = -1; num[c] = 0; g_nbi.inv[c] = -1; }
    for (int s = 0; s < NG_PAL; s++) {
        int i = g_pal[s], c = NBI_SLOT[s];
        if (i < 0 || NH_ITEMS[i].tab != 0 || g_inv[i] <= 0) continue;
        uint32_t id = nh_key_crc(NH_ITEMS[i].id);
        if (imgr && !((void *(*)(void *, uint32_t))(g_base + RVA_ITEM_LOOKUP))(imgr, id)) {
            mlog("Ninja-Werkzeuge: %s kennt der Kampf nicht - Platz %d leer", NH_ITEMS[i].id, s);
            continue;
        }
        ids[c] = (int32_t)id; num[c] = g_inv[i] > 99 ? 99 : g_inv[i];
        g_nbi.inv[c] = i; g_nbi.left[c] = g_inv[i];
        any = 1;
    }
    if (!any) { ids[0] = NB_ITEM_NONE; g_nbi.empty = 1; }
    /* v69 Nutzer: "der NPC benutzt seine eigene platte die jedoch immer random ist", Anzahl "Nach Online-Rang"
       (Rangstufe 1-4: 1, 5-7: 2, 8-10: 3); 4 verschiedene Laden-Werkzeuge, die der Kampf kennt */
    int32_t oids[NG_PAL], onum[NG_PAL], lvl = nb_cpu_level(g_nb.rank >= 1 && g_nb.rank <= NB_RANK_N ? g_nb.rank : 1),
            cnt = lvl <= 3 ? 1 : lvl <= 6 ? 2 : 3, pool[SH_N], np = 0;
    for (int k = 0; k < SH_N; k++) {
        int i = inv_find(SH_ITEM_IDS[k]);
        if (i < 0 || NH_ITEMS[i].tab != 0) continue;
        if (imgr && !((void *(*)(void *, uint32_t))(g_base + RVA_ITEM_LOOKUP))(imgr, nh_key_crc(NH_ITEMS[i].id))) continue;
        pool[np++] = i;
    }
    for (int c = 0; c < NG_PAL; c++) {
        oids[c] = -1; onum[c] = 0; g_nbi.oinv[c] = -1;
        if (!np) continue;
        int k = (int)(nb_rand() % (unsigned)np), i = pool[k];
        pool[k] = pool[--np];
        oids[c] = (int32_t)nh_key_crc(NH_ITEMS[i].id); onum[c] = cnt;
        g_nbi.oinv[c] = i; g_nbi.oleft[c] = cnt;
    }
    if (oids[0] < 0) oids[0] = NB_ITEM_NONE;
    for (int k = 0; k < 2; k++)
        if (g_nh_param[k]) {
            memcpy(g_nh_param[k] + NB_ITEM_IDS, ids, sizeof ids);
            memcpy(g_nh_param[k] + NB_ITEM_NUM, num, sizeof num);
            memcpy(g_nh_param[k] + NB_ITEM_IDS2, oids, sizeof oids);
            memcpy(g_nh_param[k] + NB_ITEM_NUM2, onum, sizeof onum);
        }
    g_stk_dirty = 1;
    (void)p;
    g_nbi.active = 1;
    mlog("Ninja-Werkzeuge im Kampf (Taste 1-4): oben %s x%d, links %s x%d, unten %s x%d, rechts %s x%d%s",
         g_nbi.inv[0] >= 0 ? NH_ITEMS[g_nbi.inv[0]].id : "-", num[0], g_nbi.inv[1] >= 0 ? NH_ITEMS[g_nbi.inv[1]].id : "-",
         num[1], g_nbi.inv[2] >= 0 ? NH_ITEMS[g_nbi.inv[2]].id : "-", num[2],
         g_nbi.inv[3] >= 0 ? NH_ITEMS[g_nbi.inv[3]].id : "-", num[3], any ? "" : " (Palette leer)");
    mlog("Ninja-Werkzeuge Herausforderer (Rangstufe %d, je %d): oben %s, links %s, unten %s, rechts %s", lvl + 1, cnt,
         g_nbi.oinv[0] >= 0 ? NH_ITEMS[g_nbi.oinv[0]].id : "-", g_nbi.oinv[1] >= 0 ? NH_ITEMS[g_nbi.oinv[1]].id : "-",
         g_nbi.oinv[2] >= 0 ? NH_ITEMS[g_nbi.oinv[2]].id : "-", g_nbi.oinv[3] >= 0 ? NH_ITEMS[g_nbi.oinv[3]].id : "-");
}
/* Kampfende/Abbruch: Verbrauch vom Besitz abziehen, leere Items aus der Palette, speichern */
static void nbi_finish(const char *why) {
    if (!g_nbi.active) return;
    int changed = 0;
    for (int s = 0; s < NG_PAL; s++) {
        int i = g_nbi.inv[s], u = g_nbi.used[s];
        if (i < 0 || u <= 0) continue;
        g_inv[i] = g_inv[i] > u ? g_inv[i] - u : 0;
        mlog("Ninja-Werkzeuge: %s %dx verbraucht - Besitz jetzt %d", NH_ITEMS[i].id, u, g_inv[i]);
        if (!g_inv[i])
            for (int t = 0; t < NG_PAL; t++)
                if (g_pal[t] == i) g_pal[t] = -1;
        changed = 1;
    }
    if (changed) inv_save();
    mlog("Ninja-Werkzeuge: Kampf vorbei (%s)%s", why, changed ? " - gespeichert" : " - nichts verbraucht");
    memset(&g_nbi, 0, sizeof g_nbi);
    g_stk_dirty = 1;
}
/* Eigenschaften weg, ohne das Kostuem der Figurenauswahl (g_nh_sel_costume) zu veraendern */
static void nb_props_remove(void) {
    int keep = g_nh_sel_costume;
    if (g_nh_param[0] || g_nh_param[1]) nh_prop_remove();
    g_nh_sel_costume = keep;
}
/* v55: ccSurvivalManager waehrend des Kampfs ausblenden / zurueckschreiben */
#define RVA_SURVIVAL_MGR_PTR   0x21bcea0
#define RVA_BMS_STATE_FINALIZE 0x878560
static void nb_surv_hide(void) {
    uint8_t **slot = (uint8_t **)(g_base + RVA_SURVIVAL_MGR_PTR);
    if (!g_nb_fin_hooked || !*slot || g_nb.surv) return;
    g_nb.surv = *slot;
    *slot = NULL;
    mlog("Ninja Battle: Survival-Verwalter %p fuer den Kampf ausgeblendet", g_nb.surv);
}
static void nb_surv_restore(const char *why) {
    uint8_t **slot = (uint8_t **)(g_base + RVA_SURVIVAL_MGR_PTR);
    if (!g_nb.surv) return;
    if (!*slot) {
        *slot = g_nb.surv;
        mlog("Ninja Battle: Survival-Verwalter %p zurueck (%s)", g_nb.surv, why);
    } else {
        mlog("Ninja Battle: Survival-Verwalter schon neu angelegt (%p) - alter %p bleibt weg (%s)", *slot, g_nb.surv, why);
    }
    g_nb.surv = NULL;
}
/* Vorschalthaken ccStateBattleModeSelect-Finalize (0x3 wird abgebaut): Verwalter vorher zurueck */
static void nh_bms_finalize(void *state, void *a2, void *a3, void *ret) {
    (void)state; (void)a2; (void)a3; (void)ret;
    nb_surv_restore("0x3 wird abgebaut");
}
/* Kampf endete nicht ueber 0x3 (z. B. Szenenstapel bis ins Hauptmenue geleert) */
/* v64: Kampf-Anzeige wie Online (Wunsch nach Test v62: "der erfundene Spielername wie bei Online anstatt des
   Charakternamens, mein Name von Steam, der Rang am Ende des Namens sowie die KP"). Connections zeigt im Online-Kampf
   unter den Lebensleisten gauge_net.gfx (networkHud 0x7d5b90, nur mit Online-Verwalter): all_net1p/all_net2p.
   Initialize(Name, Wellen-Stufe). Eigene lose Kopie nh_gaugenet.gfx (build_gaugenet_gfx.py) mit dem Rang-Symbol
   nut_rank_icon "nh_rank" hinter dem Namen; Text = "<Name>  <KP> KP" (Wellen-Symbol aus).
   Film: eigener Film beim ersten Bild der Kampf-Leisten (Update 0x73a7f0, Vorschalthaken), sichtbar wie die Kampf-
   Anzeige (0x73eab0 einblenden / 0x73eb30 ausblenden, Vorschalthaken). Nur im Ninja Battle (g_bh.on). Spieler = Steam-
   Name (steam_api64 SteamFriends()->GetPersonaName), Rang aus den eigenen KP (Speicherdatei kp=, Sieg/Niederlage siehe
   nb_after_battle). */
#define BH_ROOT "_root.all_nut"
#define RVA_GAUGE_UPDATE  0x73a7f0
#define RVA_DUEL_HUD_SHOW 0x73eab0
#define RVA_DUEL_HUD_HIDE 0x73eb30
#define BH_TXT_X   41.0       /* txt_id in nut_net1p */
#define BH_RANK_GAP 30.0      /* Rang-Symbol-Mitte hinter dem Textende */
#define BH_CHAR_W  14.0       /* Ersatz, falls GetTextFieldWidth nichts liefert */
#define BH_RANK_Y  128.0      /* v68 Nutzer: Rang unter der dunklen Leiste (neben den orangen Kugeln); Test-Bild v67:
                                 Textmitte y 26 = Bildschirm 77, Leisten-Unterkante ~180 -> Symbolmitte ~205 */
#define BH_RANK_SCALE 0.29   /* v70: Film 0.22 -> ~1.3x */
/* v76 Nutzer (Kampf-HUD unter der Leiste: Rang links, Titel Mitte, gegessene Items rechts; Gegner gespiegelt wie die
   uebrige Anzeige). Test-Bild v74: Leiste 1P Bildschirm ~200..840, 2P ~1080..1720; x 0 = 257 (1P) / 1674 (2P). */
/* v77 Nutzer-Bild (Abzeichen-Banner links direkt unter der H-Leiste, Mitte Bildschirm ~338/222, ~270 px breit;
   Nutzer: Rang rechts neben dem Banner, Titel zusaetzlich). Abbildung: Bildschirm x = 257 + x (1P) bzw. 1674 + x (2P),
   y Textmitte = 51 + y; Rang-Mitte = 77 + y. 2P gespiegelt: x2 = -x1 - 11. */
#define BH_RANK_X1 263.0 /* v77d Nutzer: 1 mm mehr Abstand zum Banner (v77c 257) */ // /* v77c: mit dem Banner 10 px zur Mitte (v77: 247) */ //      /* 1P: Rang-Mitte Bildschirm ~504 (v76: 43, v70..v75: 403) */
#define BH_RANK_X2 -274.0 // //     /* 2P: Bildschirm ~1416 */
#define BH_RANK_Y2 200.0 /* v81 Nutzer: minimal tiefer (v80 195) */ // /* v77d: mit dem Banner 15 px tiefer (v77c 180) */ // /* v77c Nutzer: Rang auf Banner-Hoehe (Bild v77b: Banner-Mitte ~245 +10, Rang ~220) */ //      /* v77: Rang-Mitte auf Banner-Hoehe (~222) */
#define BH_BADGE_X1 91.0 /* v77c Nutzer: "einige Pixel (2 mm)" zur Mitte, v77: 81 */ //      /* Abzeichen-Mitte Bildschirm ~338 */
#define BH_BADGE_X2 -102.0 //     /* 2P: ~1582 */
#define BH_BADGE_Y 201.0 /* v81 Nutzer: minimal tiefer (v80 196) */ // /* v77d Nutzer: 3 mm tiefer (v77c 181) */ // /* v77c Nutzer: 2 mm tiefer, v77: 171 */ //      /* Mitte ~222 */
#define BH_BADGE_SCALE 0.34   /* Abzeichen ~800 x 150 -> ~270 x 51 */
#define BH_TITLE_X1 BH_BADGE_X1 /* v77: Titel mittig unter dem Banner */
#define BH_TITLE_X2 BH_BADGE_X2
#define BH_TITLE_Y 195.0      /* Oberkante (Drehpunkt links oben) Bildschirm ~246 */
#define BH_TITLE_SIZE 24      /* Name 32 */
#define BH_TITLE_COLOR 0xFFD800 /* gelb */
#define BH_GAUGE_FILM "battleGauge" /* Connections' Kampfleiste (gauge_p) am Kampf-Leisten-Objekt, 0x73a964 */
#define NB_KP_WIN_BASE 60     /* Sieg: + 60 + 15 x Rangstufe des Gegners (1..10) */
#define NB_KP_WIN_STEP 15
#define NB_KP_LOSS     30     /* Niederlage: - 30 (nicht unter 0) */
static const uint8_t ORIG_GAUGE_UPDATE[7] = {0x48, 0x8b, 0xc4, 0x48, 0x89, 0x58, 0x10};
/* v76: Titel wie die Ninja-Info-Karte (SetCard1P 0x7c0638): 0x62fac0(text-objekt, baustein1, baustein2) setzt den Titel
   in Spielsprache und richtiger Reihenfolge (0x62ef50) zusammen. Bausteine = Index in der Sammlungsliste Art 1
   (0x5aa130([0x21d75c0], vektor, 1)); Eintrag gilt, wenn Typ-Kette (vt[0]) 0x21b5060 enthaelt; 0x5a1aa0 / 0x5a1bc0 =
   welche Sorte. Text-Objekt wie Karte+0x2a0: Ctor 0x1273620, vtable 0x1761658, std::string ab +0x18 (Laenge +0x28,
   Kapazitaet +0x30). Spieler = 0x21da01a/0x21da01c; Herausforderer = fester Zufallstitel je Name. */
#define RVA_TITLE_COMPOSE 0x62fac0
#define RVA_TITLE_IS_A    0x5a1aa0
#define RVA_TITLE_IS_B    0x5a1bc0
#define RVA_COLL_LIST     0x5aa130
#define RVA_COLLECTION    0x21d75c0
#define RVA_TITLE_TYPE    0x21b5060
#define NH_TITLE_MAX      2048
/* v77: Die Karte rechnet die gespeicherten Kennungen erst in Listen-Indizes um (0x7c3afa / 0x7c3b16:
   0x5a67b0([0x21d75c0], Art, Kennung) -> Index oder -1). v76 hat die Kennungen direkt uebergeben (falscher Titel).
   Abzeichen (Connections "Abzeichen", Nutzer-Bild "Beinaheunfall"): Kartenwert 0x21da028 & 0xfff (0xfff = keins),
   Liste Art 7 (0x10d6c0), Eintrag-Typ 0x21b5040 (0x5a1ac0); Felder wie 0x10db8d..0x10dc44: Rahmen +0x40, Symbol +0x48
   (Text), Schriftfarbe +0x50, Hintergrund +0x54, Stufe 0x59fbb0 (<= 0: 0x5a1380), Schrei-Symbol 0x59fb50, Name =
   Text zu Schluessel [+0x10] ("Medal_126" = "Der Allerstaerkste"; Listen-Index = Satz-Nr. in collectNameParam). Flash: collect_badge all_nut.CreateDesign(Name,
   Rahmen, Symbol, Farbe, Hintergrund, Stufe, Team-Text "", Team 0, Schrei) wie 0x10cc90. */
#define RVA_COLL_INDEX    0x5a67b0
#define RVA_CARD_BADGE    0x21da028
#define RVA_BADGE_TYPE    0x21b5040
#define RVA_BADGE_GRADE   0x59fbb0
#define RVA_BADGE_GRADE2  0x5a1380
#define RVA_BADGE_CRY     0x59fb50
#define RVA_MSG_TEXT      0x109b0c0
#define NH_BADGE_MAX      1024
static int16_t g_bdg[NH_BADGE_MAX];
static int g_bdg_n, g_bdg_scanned;
/* Eintrag i der Sammlungsliste "kind" mit Typ "type" (NULL = keiner) - Liste wird jedes Mal frisch geholt */
static uint8_t *nh_coll_item(int kind, int idx, uint32_t type_rva, int *count) {
    uint8_t vec[0x40], *res = NULL;
    memset(vec, 0, sizeof vec);
    ((void (*)(void *))(g_base + 0x1273620))(vec);
    *(void **)vec = g_base + 0x1776c60;
    ((void (*)(void *, void *, int))(g_base + RVA_COLL_LIST))(*(void **)(g_base + RVA_COLLECTION), vec, kind);
    uint8_t **b = *(uint8_t ***)(vec + 0x18), **e = *(uint8_t ***)(vec + 0x20);
    int n = b && e > b ? (int)(e - b) : 0;
    if (count) *count = n;
    if (idx >= 0 && idx < n && b[idx]) {
        uint8_t *it = b[idx];
        uint8_t *t = ((uint8_t *(*)(void *))(**(void ***)it))(it);
        while (t && t != g_base + type_rva) t = *(uint8_t **)(t + 0x18);
        if (t) res = it;
    }
    if (b) {
        int ctx = ((int (*)(void *))(g_base + 0x1273770))(vec);
        ((void (*)(int))(g_base + 0x1273960))(ctx);
        ((void (*)(void *))(g_base + 0x12732b0))(b);
        ((void (*)(void))(g_base + 0x1273900))();
    }
    return res;
}
static int nh_coll_index(int kind, int id) {
    if (!*(void **)(g_base + RVA_COLLECTION)) return -1;
    return ((int (*)(void *, int, int))(g_base + RVA_COLL_INDEX))(*(void **)(g_base + RVA_COLLECTION), kind, id);
}
static void nh_badge_scan(void) {
    if (g_bdg_scanned) return;
    g_bdg_scanned = 1;
    int n = 0;
    nh_coll_item(7, -1, RVA_BADGE_TYPE, &n);
    for (int i = 0; i < n && g_bdg_n < NH_BADGE_MAX; i++)
        if (nh_coll_item(7, i, RVA_BADGE_TYPE, NULL)) g_bdg[g_bdg_n++] = (int16_t)i;
    mlog("Abzeichen: %d Eintraege in der Liste, %d gueltig", n, g_bdg_n);
}
static uint8_t g_tstr[0x40];
static int g_tstr_ok;
static int16_t g_tA[NH_TITLE_MAX], g_tB[NH_TITLE_MAX];
static int g_tA_n, g_tB_n, g_t_scanned;
static void nh_title_scan(void) {
    if (g_t_scanned) return;
    g_t_scanned = 1;
    uint8_t vec[0x40];
    memset(vec, 0, sizeof vec);
    ((void (*)(void *))(g_base + 0x1273620))(vec);
    *(void **)vec = g_base + 0x1776c60;
    ((void (*)(void *, void *, int))(g_base + RVA_COLL_LIST))(*(void **)(g_base + RVA_COLLECTION), vec, 1);
    uint8_t **b = *(uint8_t ***)(vec + 0x18), **e = *(uint8_t ***)(vec + 0x20);
    int n = b && e > b ? (int)(e - b) : 0;
    for (int i = 0; i < n && i < 0x7fff; i++) {
        uint8_t *it = b[i];
        if (!it) continue;
        uint8_t *t = ((uint8_t *(*)(void *))(**(void ***)it))(it);
        while (t && t != g_base + RVA_TITLE_TYPE) t = *(uint8_t **)(t + 0x18);
        if (!t) continue;
        if (((int (*)(void *))(g_base + RVA_TITLE_IS_A))(it)) { if (g_tA_n < NH_TITLE_MAX) g_tA[g_tA_n++] = (int16_t)i; }
        else if (((int (*)(void *))(g_base + RVA_TITLE_IS_B))(it)) { if (g_tB_n < NH_TITLE_MAX) g_tB[g_tB_n++] = (int16_t)i; }
    }
    if (b) {
        int ctx = ((int (*)(void *))(g_base + 0x1273770))(vec);
        ((void (*)(int))(g_base + 0x1273960))(ctx);
        ((void (*)(void *))(g_base + 0x12732b0))(b);
        ((void (*)(void))(g_base + 0x1273900))();
    }
    mlog("Titel: %d Eintraege in der Liste, %d Sorte A, %d Sorte B", n, g_tA_n, g_tB_n);
}
/* fester Zufallstitel je Herausforderer-Name */
static void nh_title_random(int seed, int *a, int *b) {
    nh_title_scan();
    uint32_t x = (uint32_t)seed * 2654435761u + 0x9e3779b9u;
    x ^= x >> 15; x *= 0x2c1b3c6du; x ^= x >> 12;
    *a = g_tA_n ? g_tA[x % (uint32_t)g_tA_n] : -1;
    x = x * 1103515245u + 12345u;
    *b = g_tB_n ? g_tB[(x >> 8) % (uint32_t)g_tB_n] : -1;
}
static const char *nh_title_text(int a, int b, char *out, size_t cap) {
    out[0] = 0;
    if (a < 0 && b < 0) return out;
    if (!g_tstr_ok) {
        ((void (*)(void *))(g_base + 0x1273620))(g_tstr);
        *(void **)g_tstr = g_base + 0x1761658;
        *(uint64_t *)(g_tstr + 0x18) = 0; *(uint64_t *)(g_tstr + 0x28) = 0; *(uint64_t *)(g_tstr + 0x30) = 0xf;
        g_tstr_ok = 1;
    }
    ((void (*)(void *, int, int))(g_base + RVA_TITLE_COMPOSE))(g_tstr, a, b);
    uint64_t len = *(uint64_t *)(g_tstr + 0x28), cp = *(uint64_t *)(g_tstr + 0x30);
    const char *t = cp >= 16 ? *(const char **)(g_tstr + 0x18) : (const char *)(g_tstr + 0x18);
    if (t && len < cap) { memcpy(out, t, len); out[len] = 0; }
    return out;
}
static const uint8_t ORIG_HUD_SHOWHIDE[6] = {0x40, 0x53, 0x48, 0x83, 0xec, 0x20};
static struct { int on, state, tries, vis, want, frames, names_off, hub; uint8_t *ui; char text[2][96]; char title[2][160]; } g_bh;
static int g_bh_hooked;
static const char *bh_steam_name(void) {
    static char name[64];
    static int tried;
    if (!tried) {
        tried = 1;
        HMODULE h = GetModuleHandleA("steam_api64.dll");
        void *(*friends)(void) = h ? (void *(*)(void))GetProcAddress(h, "SteamAPI_SteamFriends_v017") : NULL;
        const char *(*persona)(void *) =
            h ? (const char *(*)(void *))GetProcAddress(h, "SteamAPI_ISteamFriends_GetPersonaName") : NULL;
        void *f = friends ? friends() : NULL;
        const char *s = f && persona ? persona(f) : NULL;
        if (s && s[0]) snprintf(name, sizeof name, "%s", s);
        mlog("Kampf-Anzeige: Steam-Name %s (%u Zeichen)", name[0] ? "gefunden" : "FEHLT (Ersatz 'Spieler')",
             (unsigned)strlen(name));
    }
    return name[0] ? name : "Spieler";
}
static int bh_call(const char *obj, const char *fn, GfxVal *a, int n, double *ret) {
    GfxVal r;
    gv(&r, 0);
    ((void (*)(void *, const char *, const char *, const char *, void *, void *, int))(g_base + RVA_UI_INVOKE))(
        g_bh.ui, BH_PATH, obj, fn, &r, a, n);
    int t = r.type & 0x8f, ok = t >= 2 && t <= 6;
    if (ret) *ret = t == 5 ? r.v.d : (t == 3 || t == 4) ? (double)(int32_t)r.v.i : -1.0;
    gv_free(&r);
    return ok;
}
static void bh_set(const char *obj, const char *prop, double v) {
    GfxVal g;
    gv_num(&g, v);
    ((void (*)(void *, const char *, const char *, const char *, void *))(g_base + RVA_UI_SET))(g_bh.ui, BH_PATH, obj, prop, &g);
}
static void bh_free(void) {
    if (g_bh.ui) {
        ((void (*)(void *, const char *))(g_base + 0x72bb50))(g_bh.ui, BH_PATH);
        void (**vt)(void *, int) = *(void (***)(void *, int))g_bh.ui;
        vt[0](g_bh.ui, 1);
        mlog("Kampf-Anzeige: entfernt (%d Bilder)", g_bh.frames);
    }
    memset(&g_bh, 0, sizeof g_bh);
}
/* Name + KP + Rang je Seite (1 = Spieler links, 2 = Herausforderer rechts) */
/* v77: Abzeichen-Banner einer Seite. Spieler: Kartenwert; Herausforderer: fester Zufall je Name. */
static void bh_badge_side(int side, const char *obj) {
    char sub[64];
    snprintf(sub, sizeof sub, "%s.nh_badge", obj);
    uint8_t *it = NULL;
    int grade = 0, id = -1, idx = -1;
    if (side == 1) {
        id = *(uint16_t *)(g_base + RVA_CARD_BADGE) & 0xfff;
        if (id != 0xfff) idx = nh_coll_index(7, id);
        if (idx >= 0) it = nh_coll_item(7, idx, RVA_BADGE_TYPE, NULL);
        if (it) {
            grade = ((int (*)(void *))(g_base + RVA_BADGE_GRADE))(it);
            if (grade <= 0) grade = ((int (*)(void *))(g_base + RVA_BADGE_GRADE2))(it);
        }
    } else {
        nh_badge_scan();
        if (g_bdg_n) {
            uint32_t x = (uint32_t)g_nb.name * 2246822519u + 0x165667b1u;
            x ^= x >> 13; x *= 0x5bd1e995u; x ^= x >> 15;
            idx = g_bdg[x % (uint32_t)g_bdg_n];
            it = nh_coll_item(7, idx, RVA_BADGE_TYPE, NULL);
            if (it) {
                int st = 0;
                for (int k = 0; k < 18; k++) st += *(int32_t *)(it + 0x5c + 4 * k) != -1;
                grade = 1 + (int)((x >> 8) % (uint32_t)(st > 0 ? st : 1));
            }
        }
    }
    /* v77b: Schluessel = [Eintrag+0x10] (0x10d8f7 -> Text 0x109b180); +0x28 war falsch (Spiel v77: "kein Abzeichen") */
    const char *key = it ? *(const char **)(it + 0x10) : NULL;
    const char *icon = it ? *(const char **)(it + 0x48) : NULL;
    if (!it || !key || !icon || IsBadReadPtr(key, 4) || IsBadReadPtr(icon, 4)) {
        bh_set(sub, "alpha", 0.0);
        mlog("Kampf-Anzeige: Seite %d kein Abzeichen (Kennung %d, Index %d)", side, id, idx);
        return;
    }
    const char *txt = ((const char *(*)(const char *))(g_base + RVA_MSG_TEXT))(key);
    int cry = ((int (*)(void *))(g_base + RVA_BADGE_CRY))(it);
    GfxVal a[9];
    gv_str(&a[0], txt ? txt : "");
    gv_num(&a[1], *(int32_t *)(it + 0x40));
    gv_str(&a[2], icon);
    gv_num(&a[3], *(int32_t *)(it + 0x50));
    gv_num(&a[4], *(int32_t *)(it + 0x54));
    gv_num(&a[5], grade);
    gv_str(&a[6], "");
    gv_num(&a[7], 0.0);
    gv_num(&a[8], cry);
    bh_set(sub, "x", side == 1 ? BH_BADGE_X1 : BH_BADGE_X2);
    bh_set(sub, "y", BH_BADGE_Y);
    bh_set(sub, "scaleX", BH_BADGE_SCALE); bh_set(sub, "scaleY", BH_BADGE_SCALE);
    bh_call(sub, "CreateDesign", a, 9, NULL);
    mlog("Kampf-Anzeige: Seite %d Abzeichen Index %d '%s' (%s) Rahmen %d Symbol %s Farbe %d Grund %d Stufe %d", side, idx,
         key, txt ? txt : "?", *(int32_t *)(it + 0x40), icon, *(int32_t *)(it + 0x50), *(int32_t *)(it + 0x54), grade);
}
static void bh_fill_side(int side, const char *name, int kp, int rank, int ta, int tb) {
    char obj[48], sub[64];
    GfxVal a[2];
    double w = -1.0;
    snprintf(obj, sizeof obj, BH_ROOT ".all_net%dp", side);
    if (side == 1) snprintf(g_bh.text[0], sizeof g_bh.text[0], "%s  %d KP", name, kp);
    else snprintf(g_bh.text[1], sizeof g_bh.text[1], "%d KP  %s", kp, name); /* v68 Nutzer: 2P erst KP, dann Name */
    gv_str(&a[0], g_bh.text[side - 1]); gv_num(&a[1], 0.0);
    bh_call(obj, "Initialize", a, 2, NULL);
    snprintf(sub, sizeof sub, "%s.nh_rank", obj);
    gv_num(&a[0], rank);
    bh_call(sub, "setRank", a, 1, NULL);
    snprintf(sub, sizeof sub, "%s.txt_id", obj);
    int got = bh_call(sub, "GetTextFieldWidth", NULL, 0, &w) && w > 1.0;
    if (!got) w = (double)strlen(g_bh.text[side - 1]) * BH_CHAR_W;
    /* v76: Titel gelb in der Mitte unter der Leiste */
    nh_title_text(ta, tb, g_bh.title[side - 1], sizeof g_bh.title[0]);
    snprintf(sub, sizeof sub, "%s.nh_title", obj);
    double tw = -1.0;
    if (0) { /* v77c Nutzer: gelben Titel-Text ("Shinobi aus Konoha-Gakure") weg - nur das Banner */
        GfxVal t;
        gv_num(&t, BH_TITLE_SIZE); bh_call(sub, "SetTextSize", &t, 1, NULL);
        gv_num(&t, 560.0); bh_call(sub, "SetTextFieldWidth", &t, 1, NULL);
        gv_num(&t, (double)BH_TITLE_COLOR); bh_call(sub, "SetTextColor", &t, 1, NULL);
        gv_str(&t, g_bh.title[side - 1]); bh_call(sub, "SetText", &t, 1, NULL);
        if (!bh_call(sub, "GetTextFieldWidth", NULL, 0, &tw) || tw <= 1.0)
            tw = (double)strlen(g_bh.title[side - 1]) * BH_CHAR_W * BH_TITLE_SIZE / 32.0;
        bh_set(sub, "x", (side == 1 ? BH_TITLE_X1 : BH_TITLE_X2) - tw / 2.0);
        bh_set(sub, "y", BH_TITLE_Y);
    } else
        bh_set(sub, "alpha", 0.0);
    mlog("Kampf-Anzeige: Seite %d Titel %d/%d '%s' (Breite %.0f)", side, ta, tb, g_bh.title[side - 1], tw);
    snprintf(sub, sizeof sub, "%s.nh_rank", obj);
    bh_set(sub, "x", side == 1 ? BH_RANK_X1 : BH_RANK_X2);
    bh_set(sub, "y", BH_RANK_Y2);
    bh_set(sub, "scaleX", BH_RANK_SCALE); bh_set(sub, "scaleY", BH_RANK_SCALE); /* v70 Nutzer: "etwas klein" */
    bh_badge_side(side, obj); /* v77 */
    mlog("Kampf-Anzeige: Seite %d '%s' Rang %d, Textbreite %.0f (%s)", side, side == 1 ? "(Steam-Name)" : g_bh.text[1], rank,
         w, got ? "GetTextFieldWidth" : "geschaetzt");
}
static void bh_step(void) {
    if (!g_bh.on || g_bh.state == 9 || !g_mm.ok || !g_mm.loader) return;
    g_bh.frames++;
    if (!g_bh.state) {
        if (!((int (*)(void *, const char *))(g_base + 0xc0f9a0))(g_mm.loader, BH_PATH)) {
            if (++g_bh.tries == 600) { mlog("Kampf-Anzeige: %s nach 10 s nicht geladen - aus", BH_PATH); g_bh.state = 9; }
            return;
        }
        uint8_t *ui = ((uint8_t *(*)(size_t, const char *, int))(g_base + RVA_GAME_ALLOC))(0x60, "ninjaheroes.c", __LINE__);
        if (!ui) { g_bh.state = 9; return; }
        memset(ui, 0, 0x60);
        ((void (*)(void *))(g_base + 0x72b060))(ui);
        void *h = NULL;
        if (g_bh.hub) /* v68: im Hub wie die Lebensanzeige (Ebene 4) */
            ((void *(*)(void *, void **, const char *, int, int, int))(g_base + 0x72b870))(ui, &h, BH_PATH, 1, 4, 0);
        else
            ((void *(*)(void *, void **, const char *, int, int, int))(g_base + 0x72b870))(ui, &h, BH_PATH, 1, 3, 4); /* v65: Ebene 3 wie networkHud (4 wird im Kampf nicht gezeichnet) */
        if (h) ((void (*)(void *))(g_base + 0xea5e70))(h);
        g_bh.ui = ui; g_bh.state = 1; g_bh.tries = 0; g_bh.vis = -1;
        mlog("Kampf-Anzeige: Film angelegt (UI %p, Film %p)", ui, h);
        return;
    }
    if (g_bh.state == 1) {
        void *film = ui_movie(g_bh.ui, BH_PATH);
        int ready = 0;
        if (film && ++g_bh.tries >= 2) {
            GfxVal c;
            gv(&c, 0);
            ((void (*)(void *, GfxVal *, const char *))(g_base + 0xea5d40))(film, &c, BH_ROOT ".all_net2p");
            ready = gv_isobj(&c);
            gv_free(&c);
        }
        if (!ready) {
            if (g_bh.tries >= 300) { mlog("Kampf-Anzeige: Film-Knoten nach 5 s nicht da - aus"); bh_free(); g_bh.state = 9; }
            return;
        }
        int prank = nb_rank_of_kp(g_kp);
        if (g_bh.hub) { /* v68 Nutzer: im Hub Spielername statt Figurenname - nur Name, keine Gegnerseite, kein Rang */
            GfxVal a[2];
            snprintf(g_bh.text[0], sizeof g_bh.text[0], "%s", bh_steam_name());
            gv_str(&a[0], g_bh.text[0]); gv_num(&a[1], 0.0);
            bh_call(BH_ROOT ".all_net1p", "Initialize", a, 2, NULL);
            bh_set(BH_ROOT ".all_net1p.nh_rank", "alpha", 0.0);
            bh_set(BH_ROOT ".all_net1p.nh_title", "alpha", 0.0); /* v76 */
            bh_set(BH_ROOT ".all_net1p.nh_badge", "alpha", 0.0); /* v77 */
            bh_set(BH_ROOT ".all_net2p", "alpha", 0.0);
            g_bh.state = 2;
            mlog("Hub-Name: Spielername statt Figurenname bereit nach %d Bildern", g_bh.frames);
            return;
        }
        int ta, tb, pa, pb;
        nh_title_random(g_nb.name, &ta, &tb);
        pa = nh_coll_index(1, *(int16_t *)(g_base + RVA_CARD_NAME1)); /* v77: Kennung -> Index wie die Karte */
        pb = nh_coll_index(1, *(int16_t *)(g_base + RVA_CARD_NAME2));
        mlog("Kampf-Anzeige: Spieler-Titel Kennung %d/%d -> Index %d/%d", *(int16_t *)(g_base + RVA_CARD_NAME1),
             *(int16_t *)(g_base + RVA_CARD_NAME2), pa, pb);
        bh_fill_side(1, bh_steam_name(), g_kp, prank, pa, pb);
        bh_fill_side(2, nh_names[g_nb.name], g_nb.kp, g_nb.rank >= 1 ? g_nb.rank : 1, ta, tb);
        g_bh.state = 2;
        mlog("Kampf-Anzeige: bereit nach %d Bildern - Spieler Rang %d (%d KP) gegen '%s' Rang %d (%d KP)", g_bh.frames, prank,
             g_kp, nh_names[g_nb.name], g_nb.rank, g_nb.kp);
    }
    if (g_bh.vis != g_bh.want) {
        GfxVal a;
        gv_bool(&a, g_bh.want);
        bh_call(BH_ROOT, "SetVisible", &a, 1, NULL);
        /* v66: Connections' networkHud zeigt sich mit all_nut.gotoAndPlay("in") (0x7d5f70), weg mit "out" (0x7d6000);
           ohne "in" bleibt die Anzeige im Startbild ausserhalb des Bildes (Test v65: unsichtbar) */
        GfxVal l;
        gv_str(&l, g_bh.want ? "in" : "out");
        bh_call(BH_ROOT, "gotoAndPlay", &l, 1, NULL);
        mlog("Kampf-Anzeige: %s (Bild %d)", g_bh.want ? "eingeblendet" : "ausgeblendet", g_bh.frames);
        g_bh.vis = g_bh.want;
    }
}
/* v65: Belohnung wie im Duell-Modus (Connections ccUiBattleResult, data/duel/resultGradeParam):
   Leben  = max(0, Runden*100 - Schaden)   (Kampfprotokoll [0x21d74c8]: +0x131d28 Runden Team 0, +0x2a0 Schaden float)
   Zeit   = max(0, Runden*Zeitlimit - Summe Rundenzeiten)  (+0x140 Zeitlimit, <0 -> 99; Rundenzeit 0x94ead0(+0x1f0, i),
            Rundensieger +0x28c[i] 1/2; je Runde 1..98 s eine Sekunde weniger)
   Bonus  = Summe der NORMAL_*-Zaehler * Faktor (Zaehler = Getter-Funktionen der Ergebnis-Tabelle 0x915000)
   Punkte = (int)(Leben*0.2) + (int)(Zeit*0.2) + Bonus  -> Rang S/A/B/C/D ab 90/70/45/20/0 (mehrere Runden: 180/140/90/40)
   Ryo    = Rang-Wert (1600/1360/1200/960/800) * ((int)(Leben*0.8) + (int)(Zeit*0.8) + Bonus) / 100   (0x913780)
   Die Werte werden waehrend des Kampfes jedes 10. Bild festgehalten (nach dem Kampf ist das Protokoll ungewiss). */
#define RVA_BATTLE_REC 0x21d74c8
#define RVA_REC_TEAM   0x951760
#define RVA_ROUND_TIME 0x94ead0
static const struct { const char *key; uint32_t fn; int mult; } DR_BONUS[] = {
    {"Kombo", 0x914f00, 1}, {"Wurf", 0x916070, 2}, {"Ninjutsu", 0x9159f0, 2}, {"Ougi", 0x915b70, 3},
    {"Teamangriff", 0x915cd0, 5}, {"Erwachen", 0x914cb0, 3}, {"Team-Erwachen", 0x915d30, 5}, {"Ausweichen", 0x9156a0, 1},
    {"Chakra-Abbruch", 0x914d80, 1}, {"Deckungsbruch", 0x9158c0, 3}, {"CPU-Stufe", 0x914fb0, 20},
    {"Konter", 0x914c80, 3}, {"Unterstuetzung", 0x915fb0, 1}, {"Anfuehrerwechsel", 0x914e10, 1}, {"Item", 0x915920, 1}};
#define DR_N ((int)(sizeof DR_BONUS / sizeof DR_BONUS[0]))
static const char DR_RANK_CH[5] = {'S', 'A', 'B', 'C', 'D'};
static const int DR_RANK_MIN[2][5] = {{90, 70, 45, 20, 0}, {180, 140, 90, 40, 0}};
static const int DR_RANK_RYO[5] = {1600, 1360, 1200, 960, 800};
static struct { int on, frames, valid, rounds, life, time, bonus, cnt[DR_N], score, rank, ryo; } g_dr;
static void dr_calc(int life, int time, int bonus, int multi) {
    g_dr.score = (int)((float)life * 0.2f) + (int)((float)time * 0.2f) + bonus;
    g_dr.rank = 4;
    for (int r = 0; r < 5; r++) if (g_dr.score >= DR_RANK_MIN[multi][r]) { g_dr.rank = r; break; }
    int money = (int)((float)life * 0.2f * 4.0f) + (int)((float)time * 0.2f * 4.0f) + bonus;
    g_dr.ryo = DR_RANK_RYO[g_dr.rank] * money / 100;
}
static void dr_snapshot(void) {
    uint8_t *rec = *(uint8_t **)(g_base + RVA_BATTLE_REC);
    if (!rec || !((void *(*)(void *, int, int))(g_base + RVA_REC_TEAM))(rec, 0, 0)) return;
    int r0 = *(int *)(rec + 0x131d28), r1 = *(int *)(rec + 0x131d2c), tl = *(int *)(rec + 0x140), tot = r0 + r1, sum = 0;
    if (tl < 0) tl = 99;
    if (tot > 16) tot = 16;
    int life = (int)((float)r0 * 100.0f - (float)(int)*(float *)(rec + 0x2a0));
    for (int i = 0; i < tot; i++) {
        int w = *(int *)(rec + 0x28c + i * 4);
        if (w != 2 && w != 1) continue;
        int e = ((int (*)(void *, int))(g_base + RVA_ROUND_TIME))(rec + 0x1f0, i);
        sum += e;
        if (e != tl && (unsigned)(e - 1) <= 0x61) sum--;
        if (sum < 0) sum = 0;
    }
    int time = r0 * tl - sum, bonus = 0;
    for (int k = 0; k < DR_N; k++) {
        int c = ((int (*)(int))(g_base + DR_BONUS[k].fn))(0);
        g_dr.cnt[k] = c;
        if (c > 0) bonus += c * DR_BONUS[k].mult;
    }
    g_dr.rounds = r0; g_dr.life = life > 0 ? life : 0; g_dr.time = time > 0 ? time : 0; g_dr.bonus = bonus;
    dr_calc(g_dr.life, g_dr.time, bonus, *(int *)(rec + 0x131d30) != 1);
    g_dr.valid = 1;
}

/* v68 Nutzer: Storm-4-Beute im Kampf ("Bronzen Kunais ... die gleiche anzeige mit sound und effekt nur mit random Ninja
   werkzeuge", Antwort "Wie Storm 4"). Regel wie S4/Connections ccBattleDropItemManager::Update (Connections 0x51d0a0, dort
   nie aufgerufen): 10 Stufen (Start 10); faellt das Leben einer Seite unter (Rest-1)/10, gibt es mit 70 % Beute (spaet
   erzwungen, wenn noch < 3 gegeben und Rest <= 3); Rest -1. Seltenheit wie S4 (r 0..99: <=10 Stufe 3, <=30 Stufe 2,
   <=60 Stufe 1, sonst 0). Statt COSTUME_MATERIAL (Kunais) ein Ninja-Werkzeug der Preisstufe.
   Anzeige wie die Connections-Missionsbelohnung 0x73d570: Kugel 0x537f90([0x21d7520], 0 = aus dem Gegner) und
   0x79ad40([0x21d7608], Item-Eintrag 0xae7230([[0x21d7490]+0xd8], CRC), Anzahl) -> icon_item2/cutin_get (Symbol
   duel_item/c_bat_xxx; Ton beim Start nativ 0x7757f0). Kommt die Kugel an, ruft das Spiel RequestPlayEff 0x775790
   (AS + Ton 0x28); dessen AS-Effekt 'eff_mtr'+int((Symbol-600)/10) gibt es nur fuer Material (>= 600), darum spielen
   wir genau dort (Rueckkehr 0x7757d1) eff_mtr1..4 nach Seltenheit dazu. */
#define RVA_LOOT_PLAYER  0x94b3b0  /* (Team-Satz [0x21d74c8]+0x18+Team*0x90, 0) -> Figur; vt+0xcc8 Leben, +0xcd0 Max */
#define RVA_LOOT_BALL    0x537f90
#define RVA_LOOT_UI_REQ  0x79ad40
#define RVA_LOOT_RET_EFF 0x7757d1  /* RequestPlayEff-Aufruf in ccUiFlashDropItem 0x775790 */
#define RVA_BALL_MGR     0x21d7520
#define RVA_UI_FLASH_MGR 0x21d7608
#define LOOT_STEPS 10
static void dt_call(void *ui, const char *path, const char *obj, const char *fn, GfxVal *a, int n);
static struct { int on, left, given, tq[8], nq, got[8], ngot, nm[8], nn, txt_gap; void *txt_di;
                int lay_frames, lay_logged, lay_fr; double lay_w; const char *lay_path; } g_loot;
/* tq: Seltenheit je Einblendung (-1 = Kunai, Effekt nativ); nm: Item je Einblendung fuer "... erhalten!" */
static int loot_tier_of(int i) { int b = NH_ITEMS[i].buy; return b <= 1000 ? 0 : b <= 2000 ? 1 : b <= 6000 ? 2 : 3; }
static float loot_life(int team) {
    uint8_t *set = *(uint8_t **)(g_base + RVA_BTL_ITEM_SET);
    if (!set) return -1.0f;
    uint8_t *pl = ((uint8_t *(*)(void *, int))(g_base + RVA_LOOT_PLAYER))(set + 0x18 + team * 0x90, 0);
    if (!pl) return -1.0f;
    void **vt = *(void ***)pl;
    float l = ((float (*)(void *))vt[0xcc8 / 8])(pl), m = ((float (*)(void *))vt[0xcd0 / 8])(pl);
    return m > 0.0f ? l / m : -1.0f;
}
static int loot_pick(int tier) {
    int c[SH_N], n = 0;
    for (int t = tier; t >= 0 && !n; t--) /* keine Werkzeuge der Stufe -> naechst guenstigere */
        for (int k = 0; k < SH_N; k++) {
            int i = inv_find(SH_ITEM_IDS[k]);
            if (i >= 0 && loot_tier_of(i) == t) c[n++] = i;
        }
    return n ? c[nb_rand() % (unsigned)n] : -1;
}
static void loot_give(int i, int tier) {
    if (g_inv[i] < 99) g_inv[i]++;
    if (g_loot.nn < 8) g_loot.nm[g_loot.nn++] = i;
    if (g_loot.ngot < 8) g_loot.got[g_loot.ngot++] = i;
    uint8_t *gm = *(uint8_t **)(g_base + 0x21d7490);
    void *mgr = NULL, *info = NULL;
    if (gm && safe_read(gm + 0xd8, &mgr, 8) && mgr)
        info = ((void *(*)(void *, uint32_t))(g_base + RVA_ITEM_LOOKUP))(mgr, nh_key_crc(NH_ITEMS[i].id));
    void *ball = *(void **)(g_base + RVA_BALL_MGR), *ui = *(void **)(g_base + RVA_UI_FLASH_MGR);
    if (ball) ((void (*)(void *, int))(g_base + RVA_LOOT_BALL))(ball, 0);
    if (info && ui) {
        ((void (*)(void *, void *, int))(g_base + RVA_LOOT_UI_REQ))(ui, info, 1);
        if (g_loot.nq < 8) g_loot.tq[g_loot.nq++] = NH_ITEMS[i].tab == 0 ? tier : -1;
    }
    mlog("Ninja Battle: Beute %s (Stufe %d, Preis %d) - Kugel %s, Anzeige %s, Besitz %d", NH_ITEMS[i].name, tier,
         NH_ITEMS[i].buy, ball ? "ja" : "nein", info && ui ? "ja" : "nein", g_inv[i]);
}
/* v85b (Test v85: ABSTURZ exe+72c906 beim 2. Beute-Item): 0x72c850 (Eigenschaft setzen) holt das Objekt mit
   GetVariable 0xea5d40 und liest es ohne Pruefung -> fehlt das Objekt (Einblendung gerade umgebaut/zu), Lesefehler bei 0.
   Vor jedem Zugriff auf die Einblendung pruefen, ob Film und Objekt da sind. */
static int cut_has(void *di, const char *path, const char *obj) {
    if (!di || !path) return 0;
    void *film = ui_movie((uint8_t *)di, path);
    if (!film) return 0;
    GfxVal c;
    gv(&c, 0);
    ((void (*)(void *, GfxVal *, const char *))(g_base + 0xea5d40))(film, &c, obj);
    int ok = gv_isobj(&c);
    gv_free(&c);
    return ok;
}
static int g_cut_miss;
static int cut_need(void *di, const char *path, const char *obj, const char *why) {
    if (cut_has(di, path, obj)) return 1;
    if (g_cut_miss++ < 20) mlog("Ninja Battle: Beute-Anzeige %s fehlt (%s) - uebersprungen", obj, why);
    return 0;
}
/* Kugel angekommen (nativer RequestPlayEff): Seltenheits-Effekt der aeltesten Beute dazu */
static void loot_eff(void *di, const char *path) {
    if (!g_loot.on || !g_loot.nq) return;
    char lab[16];
    int t = g_loot.tq[0];
    memmove(g_loot.tq, g_loot.tq + 1, sizeof g_loot.tq - sizeof g_loot.tq[0]);
    g_loot.nq--;
    if (t < 0) return; /* Kunai: Effekt eff_mtrN spielt das Spiel selbst */
    snprintf(lab, sizeof lab, "eff_mtr%d", t + 1);
    if (!cut_need(di, path, "_root.all_nut.all_cutin_get.mc_eff", "Effekt")) return;
    GfxVal a[1], v;
    gv_str(&a[0], lab);
    dt_call(di, path, "_root.all_nut.all_cutin_get.mc_eff", "gotoAndPlay", a, 1);
    gv_bool(&v, 1);
    ((void (*)(void *, const char *, const char *, const char *, void *))(g_base + RVA_UI_SET))(di, path,
        "_root.all_nut.all_cutin_get.mc_eff", "visible", &v);
    mlog("Ninja Battle: Beute-Effekt %s", lab);
}
/* v70 Nutzer: "bei der Ankuendigung welches item du bekommen hast auch steht Erhalten" - nativer Text "<var 1> erhalten!"
   (Connections-Nachricht); laeuft eine neue Einblendung (ccUiFlashDropItem gestartet), all_nut.m_str tauschen -
   UpdateSingle schreibt txt_mtr jedes Bild aus m_str und passt mc_bg (Breite + Rand) selbst an */
#define LOOT_TXT_Y 690.0
#define LOOT_TXT        "Erhalten!"
#define LOOT_TX         170.0 /* v89: Ruhelage des Textes im Original (Text bleibt unberuehrt) */
#define LOOT_ICON_GAP   50.0
#define LOOT_LAY_FRAMES 30
#define LOOT_MIN_W      40.0
#define LOOT_OBJ        "_root.all_nut.all_cutin_get"
static void loot_text(void) {
    uint8_t *ui = *(uint8_t **)(g_base + RVA_UI_FLASH_MGR), *di = NULL, *st = NULL;
    int started = 0;
    if (!g_loot.nn || !ui || !safe_read(ui + 0x1a8, &di, 8)) return;
    if (!di) { g_loot.txt_gap = 1; return; }
    if (di == g_loot.txt_di && !g_loot.txt_gap) return;
    if (!safe_read(di + 0x50, &st, 8) || !st || !safe_read(st + 0x10, &started, 4) || !started) return;
    const char *path = NULL;
    safe_read(di + 0x58, &path, 8);
    if (!path) path = "data/ui/flash/FLASH_PLAT/icon_item2/cutin_get.swf";
    if (!cut_need(di, path, LOOT_OBJ, "Text")) return; /* v85b: naechstes Bild nochmal */
    int i = g_loot.nm[0];
    memmove(g_loot.nm, g_loot.nm + 1, sizeof g_loot.nm - sizeof g_loot.nm[0]);
    g_loot.nn--;
    g_loot.txt_di = di; g_loot.txt_gap = 0;
    char txt[128];
    /* v85 (Test v84: "beim Erhalten eines neuen Items erst 'Erhalten!' und dann das Bild"; Wahl: nebeneinander - links
       "Erhalten!", rechts daneben das Item-Bild): nur "Erhalten!", Bild/Effekt rechts davon (loot_layout) */
    snprintf(txt, sizeof txt, "%s", LOOT_TXT);
    g_loot.lay_frames = LOOT_LAY_FRAMES; g_loot.lay_w = -1.0; g_loot.lay_path = path; g_loot.lay_fr = -1;
    GfxVal v;
    gv_str(&v, txt);
    ((void (*)(void *, const char *, const char *, const char *, void *))(g_base + RVA_UI_SET))(di, path, "_root.all_nut",
                                                                                             "m_str", &v);
    /* v78 Nutzer: "erhalten" tiefer - "ueber den Ninja-Tools aber etwas hoeher". cutin_get: all_cutin_get oben bei
       y 247 (lay_1), native untere Lage lay_2 bei y 748 (direkt ueber den Werkzeug-Kreisen ab ~815) -> LOOT_TXT_Y */
    gv_num(&v, LOOT_TXT_Y);
    ((void (*)(void *, const char *, const char *, const char *, void *))(g_base + RVA_UI_SET))(di, path,
        "_root.all_nut.all_cutin_get", "y", &v);
    mlog("Ninja Battle: Beute-Text '%s' fuer %s (y %.0f)", txt, NH_ITEMS[i].name, LOOT_TXT_Y);
}
/* v85: cutin_get Bild 11 (all_cutin_get): Hintergrund ab x 0 (Breite = Text + 300), Bild-Mitte x 126, Text ab x 170
   (Zeitstrahl schiebt Bild/Text beim Einfliegen 20 px). Neu: Text ab LOOT_TX, Bild (dmy_icon_mtr) + Seltenheits-Effekt
   (mc_eff) mit der Mitte LOOT_ICON_GAP rechts vom Textende. Gesetzt per Skript-Eigenschaft x -> Scaleform nimmt die
   Zeitstrahl-Bewegung danach nicht mehr (AcceptAnimMoves). Textbreite aus txt_mtr.GetTextFieldWidth; die ersten Bilder
   steht evtl. noch der native Text -> LOOT_LAY_FRAMES Bilder lang nachmessen. */
/* v87 (Test v86: "Erhalten!" und Item-Bild nicht zu sehen): cutin_get Sprite 11 blendet mc_item_txt (Tiefe 4) und
   dmy_icon_mtr (Tiefe 6) per Farbtransformation ein/aus (Bild 1 Alpha 0, 3..6 = 0,25..1, 10..14 = 0,8..0) und schiebt
   sie dabei (x 160..170, 166..150). Seit v85 setzte die DLL x per Skript -> Scaleform haelt danach auch Alpha fest =
   Stand Bild 1 (0) -> unsichtbar. Jetzt jedes Bild: Zeitstrahl-Bild von all_cutin_get lesen und x + alpha wie das
   Original selbst setzen (Text links ab LOOT_TX, Bild rechts daneben). */
static const double LOOT_DX[14] = {0, -10, -7.5, -5, -2.5, 0, 0, 0, 0, -4, -8, -12, -16, -20};
/* v89 (Test v88: Bild zu weit rechts, "Erhalten!" weiter unsichtbar): sobald die DLL x von mc_item_txt setzte (seit v85),
   war der Text weg - v84 (ohne Skript-x) zeigte ihn. Jetzt bleibt mc_item_txt ganz beim Zeitstrahl (Ruhelage x 170);
   nur Bild + Effekt stehen rechts daneben. Bild-Alpha laut Datei wie der Text (Bild 1+2 = 0, 3..6 = .25..1). */
static const double LOOT_AI[14] = {0, 0, .25, .5, .75, 1, 1, 1, 1, .8, .6, .4, .2, 0};   /* Bild (Tiefe 6) */
static int cut_num(void *di, const char *path, const char *expr, double *out) {
    void *film = ui_movie((uint8_t *)di, path);
    if (!film) return 0;
    GfxVal c;
    gv(&c, 0);
    ((void (*)(void *, GfxVal *, const char *))(g_base + 0xea5d40))(film, &c, expr);
    int t = c.type & 0x8f, ok = 1;
    if (t == 5) *out = c.v.d;
    else if (t == 3 || t == 4) *out = (double)(int32_t)c.v.i;
    else if (t == 2) *out = (double)(c.v.i & 0xff); /* v89: Wahrheitswert */
    else ok = 0;
    gv_free(&c);
    return ok;
}
static void loot_layout(void) {
    if (!g_loot.txt_di) return;
    uint8_t *ui = *(uint8_t **)(g_base + RVA_UI_FLASH_MGR), *di = NULL;
    if (!ui || !safe_read(ui + 0x1a8, &di, 8) || di != g_loot.txt_di) { g_loot.lay_frames = 0; return; }
    const char *path = g_loot.lay_path ? g_loot.lay_path : "data/ui/flash/FLASH_PLAT/icon_item2/cutin_get.swf";
    if (!cut_has(di, path, LOOT_OBJ ".mc_item_txt.txt_mtr") || !cut_has(di, path, LOOT_OBJ ".mc_item_txt") ||
        !cut_has(di, path, LOOT_OBJ ".dmy_icon_mtr") || !cut_has(di, path, LOOT_OBJ ".mc_eff")) return; /* v85b */
    typedef void (*SetFn)(void *, const char *, const char *, const char *, void *);
    GfxVal r, v;
    if (g_loot.lay_frames > 0) { /* Textbreite messen (die ersten Bilder steht evtl. noch der native Text) */
        g_loot.lay_frames--;
        gv(&r, 0);
        ((void (*)(void *, const char *, const char *, const char *, void *, void *, int))(g_base + RVA_UI_INVOKE))(
            di, path, LOOT_OBJ ".mc_item_txt.txt_mtr", "GetTextFieldWidth", &r, NULL, 0);
        int t = r.type & 0x8f;
        double w = t == 5 ? r.v.d : (t == 3 || t == 4) ? (double)(int32_t)r.v.i : -1.0;
        gv_free(&r);
        /* v85b: leerer/Leer-Text zaehlt nicht */
        if (w >= LOOT_MIN_W && w <= 1500.0 && w != g_loot.lay_w) {
            g_loot.lay_w = w;
            g_loot.lay_fr = -1; /* neu setzen */
            if (g_loot.lay_logged++ < 16)
                mlog("Ninja Battle: Beute-Anzeige nebeneinander - Text x %.0f (Breite %.0f), Bild x %.0f", LOOT_TX, w,
                     LOOT_TX + w + LOOT_ICON_GAP);
        }
    }
    if (g_loot.lay_w < LOOT_MIN_W) return; /* noch nichts gemessen -> Original-Zeitstrahl laufen lassen */
    double fr = 0;
    if (!cut_num(di, path, LOOT_OBJ "._currentframe", &fr) && !cut_num(di, path, LOOT_OBJ ".currentFrame", &fr)) return;
    int k = (int)fr - 1;
    if (k < 0) k = 0;
    if (k > 13) k = 13;
    if (k == g_loot.lay_fr) return;
    g_loot.lay_fr = k;
    double ix = LOOT_TX + g_loot.lay_w + LOOT_ICON_GAP;
    gv_num(&v, ix + LOOT_DX[k]);
    ((SetFn)(g_base + RVA_UI_SET))(di, path, LOOT_OBJ ".dmy_icon_mtr", "x", &v);
    gv_num(&v, LOOT_AI[k]);
    ((SetFn)(g_base + RVA_UI_SET))(di, path, LOOT_OBJ ".dmy_icon_mtr", "alpha", &v);
    gv_num(&v, ix);
    ((SetFn)(g_base + RVA_UI_SET))(di, path, LOOT_OBJ ".mc_eff", "x", &v);
    if (g_loot.lay_logged < 40 && (k == 0 || k == 5 || k == 13)) {
        g_loot.lay_logged++;
        /* v89-Diagnose: was der Text wirklich macht (Zeitstrahl) */
        double tx = -1, ta = -1, tv = -1, bw = -1;
        cut_num(di, path, LOOT_OBJ ".mc_item_txt.x", &tx);
        cut_num(di, path, LOOT_OBJ ".mc_item_txt.alpha", &ta);
        cut_num(di, path, LOOT_OBJ ".mc_item_txt.txt_mtr.visible", &tv);
        cut_num(di, path, LOOT_OBJ ".mc_bg.width", &bw);
        mlog("Ninja Battle: Beute-Anzeige Bild %d - Text (Zeitstrahl) x %.1f Alpha %.2f sichtbar %.0f, Hintergrund %.0f breit, "
             "Bild x %.1f Alpha %.2f", k + 1, tx, ta, tv, bw, ix + LOOT_DX[k], LOOT_AI[k]);
    }
}
static void loot_step(void) {
    if (!g_loot.on) { memset(&g_loot, 0, sizeof g_loot); g_loot.on = 1; g_loot.left = LOOT_STEPS; }
    loot_text();
    loot_layout(); /* v85 */
    if (g_loot.left <= 0) return;
    float a = loot_life(0), b = loot_life(1);
    if (a < 0.0f || b < 0.0f) return;
    float t = (float)(g_loot.left - 1) / (float)LOOT_STEPS;
    if (!(t > a || t > b)) return;
    /* v70 Nutzer: "je nach staerke gibt es mehr Items" (meine Beute) - Chance 50 % + 5 % je Rangstufe (55..95 %),
       Mindestbeute 2 + Rangstufe/3 (2..5); "nicht nur Items sondern Kunais" - halb Ninja-Werkzeug, halb Ninja-Schatz
       wie Storm 4 COSTUME_MATERIAL_(Stufe*5 + 1..5) (Bronze/Silber/Gold/Platin: Kunai, ANBU-Maske, Schrift, Klinge, Shuriken) */
    int lv = nb_cpu_level(g_nb.rank >= 1 && g_nb.rank <= NB_RANK_N ? g_nb.rank : 1);
    unsigned r = nb_rand() % 100, chance = 55 + 5 * (unsigned)lv;
    int need = 2 + (lv + 1) / 3;
    if (r < chance || (g_loot.given < need && g_loot.left <= need)) {
        unsigned q = nb_rand() % 100;
        int tier = q <= 10 ? 3 : q <= 30 ? 2 : q <= 60 ? 1 : 0, i;
        if (nb_rand() % 2) {
            char id[32];
            snprintf(id, sizeof id, "COSTUME_MATERIAL_%03d", tier * 5 + (int)(nb_rand() % 5) + 1);
            i = inv_find(id);
            if (i >= 0) { loot_give(i, tier); g_loot.given++; }
        } else {
            i = loot_pick(tier);
            if (i >= 0) { loot_give(i, loot_tier_of(i)); g_loot.given++; }
        }
    }
    g_loot.left--;
}
/* Sieg: Ryo (v68: keine Zufalls-Items mehr - dafuer Beute im Kampf wie Storm 4) */
static void dr_reward(int win) {
    char got[256] = "";
    g_nb_fights++;
    /* got bleibt hier leer (" " statt "+ Items"), Beute steht in der eigenen Zeile */
    if (win) {
        g_nb_wins++;
        if (!g_dr.valid) g_dr.rank = 4; /* keine Kampfwerte: wie Rang D, nur 1 Item */
        int ryo = g_dr.valid ? g_dr.ryo : 0;
        g_ryo += ryo; g_nb_ryo_won += ryo;
        if (g_ryo > 9999999) g_ryo = 9999999;
        mlog("Ninja Battle: Belohnung %d Ryo (Rang %c, Punkte %d: Leben %d, Zeit %d, Bonus %d, Runden %d%s)%s",
             ryo, DR_RANK_CH[g_dr.rank], g_dr.score, g_dr.life, g_dr.time, g_dr.bonus, g_dr.rounds,
             g_dr.valid ? "" : ", keine Kampfwerte", got); /* got: Beute im Kampf (unten) */
        if (g_dr.valid) {
            char b[512] = "";
            for (int k = 0; k < DR_N; k++)
                if (g_dr.cnt[k] > 0) { size_t l = strlen(b); snprintf(b + l, sizeof b - l, " %s %d", DR_BONUS[k].key, g_dr.cnt[k]); }
            mlog("Ninja Battle: Bonus-Zaehler:%s", b[0] ? b : " keine");
        }
        /* v71 Nutzer: Sieg = 1 Karte des Gegners, aber nur bei gutem Rang (S/A) */
        if (g_dr.valid && g_dr.rank <= 1 && g_nb.pick >= 1 && g_nb.pick <= NB_POOL_N) {
            int i = g_nb.pick - 1;
            g_nj_cards[i]++;
            mlog("Ninja Battle: Karte %s (%s) -> %d/%d", nb_pool[i].code, nb_pool[i].name, g_nj_cards[i], NJ_CARDS_NEED);
            /* v74 (Entscheidung "Karten fuer Figuren ohne Hub-Auftritt als Kampf-Beute"): zusaetzlich 1 Karte einer
               zufaelligen, noch nicht erwachten weiteren Figur (nj_extra) */
            int idx[NJ_EXTRA_N], n = 0;
            for (int k = NB_POOL_N; k < NJ_ALL_N; k++) if (!nj_awake(k)) idx[n++] = k;
            if (n) {
                int k = idx[rand() % n];
                g_nj_cards[k]++;
                mlog("Ninja Battle: Beute-Karte %s (%s) -> %d/%d", nj_code(k), nj_name(k), g_nj_cards[k], NJ_CARDS_NEED);
            }
        } else mlog("Ninja Battle: keine Karte (Rang %c)", DR_RANK_CH[g_dr.rank]);
    }
    for (int k = 0; k < g_loot.ngot; k++) {
        size_t l = strlen(got);
        snprintf(got + l, sizeof got - l, "%s%s", l ? ", " : "", NH_ITEMS[g_loot.got[k]].name);
    }
    mlog("Ninja Battle: Beute im Kampf: %s", g_loot.ngot ? got : "keine");
    g_loot.on = 0;
    mlog("Ninja Battle: Kaempfe %d, Siege %d, Ryo aus Kaempfen %d, jetzt %d Ryo", g_nb_fights, g_nb_wins, g_nb_ryo_won, g_ryo);
}

/* v69 Nutzer: Werkzeug-Anzahl im Kampf wie Storm 4, "Anzahl oben rechts", beide Seiten. duel_item.gfx (build_duel_item_gfx.py)
   hat je Kreis _root.all_nut.all_item_1p/2p.mc_item.mc_item_gauge_t/l/b/r ein smb_font "txt_stock" (Film duel_cmn,
   UI [0x21be600] wie 0x72faa0). Connections ruft beim Aufbau der Palette je Platz SetItemNum (fehlt in Connections'
   Flash) - dort (Rueckkehr 0x72fefa / 0x73059c) schreiben wir alle 4 Zahlen der Seite (ausserhalb Ninja Battles leer),
   danach bei jeder Aenderung im Kampfbild. Platz 0 oben, 1 links, 2 unten, 3 rechts. */
#define RVA_PAL_UI       0x21be600
#define RVA_PAL_RET_NUM1 0x72fefa
#define RVA_PAL_RET_NUM2 0x73059c
#define PAL_FILM "duel_cmn"
static const char *const PAL_OBJ[2] = {"_root.all_nut.all_item_1p.mc_item", "_root.all_nut.all_item_2p.mc_item"};
static const char PAL_GAUGE[NG_PAL] = {'t', 'l', 'b', 'r'};
static int stk_value(int team, int c) {
    if (!g_nbi.active) return -1;
    if (team == 0) return g_nbi.inv[c] >= 0 ? (g_nbi.left[c] > 0 ? (g_nbi.left[c] > 99 ? 99 : g_nbi.left[c]) : 0) : -1;
    return g_nbi.oinv[c] >= 0 ? (g_nbi.oleft[c] > 0 ? g_nbi.oleft[c] : 0) : -1;
}
static void stk_write(void *ui, int team) {
    if (!ui || team < 0 || team > 1) return;
    for (int c = 0; c < NG_PAL; c++) {
        char obj[96], txt[8] = "";
        int v = stk_value(team, c);
        if (v >= 0) snprintf(txt, sizeof txt, "%d", v);
        snprintf(obj, sizeof obj, "%s.mc_item_gauge_%c.txt_stock", PAL_OBJ[team], PAL_GAUGE[c]);
        GfxVal a[1];
        gv_str(&a[0], txt);
        dt_call(ui, PAL_FILM, obj, "SetText", a, 1);
    }
}
/* jedes Kampfbild: nur nach einer Aenderung (Benutzen, Kampfbeginn/-ende) */
static void stk_step(void) {
    if (!g_stk_dirty || !g_nbi.active) return;
    void *ui = *(void **)(g_base + RVA_PAL_UI);
    if (!ui) return;
    g_stk_dirty = 0;
    stk_write(ui, 0); stk_write(ui, 1);
}
/* Vorschalthaken: Kampf-Leisten-Update (jedes Kampfbild), Kampf-Anzeige ein/aus */
/* v68: Hub-Name (Lebensanzeige im Hub) - eigener nh_gaugenet-Film nur mit 1P-Namen, sichtbar wie die Lebensanzeige */
static void bh_hub_step(int show) {
    if (g_bh.on && !g_bh.hub) return; /* Kampf hat Vorrang */
    if (!g_bh.on) { memset(&g_bh, 0, sizeof g_bh); g_bh.on = 1; g_bh.hub = 1; }
    g_bh.want = show;
    bh_step();
}
static void bh_hub_free(void) { if (g_bh.hub) bh_free(); }
void nh_gauge_update(void *self, void *a2, void *a3, void *ret) {
    (void)a2; (void)a3; (void)ret;
    if (g_bh.on) bh_step();
    /* v67 Nutzer: im Ninja Battle keine Figurennamen in der Kampfleiste (dafuer Spielername in der Kampf-Anzeige).
       gauge_p: all_nut.all_gauge_1p/2p.dmy_name (Namensbild); jedes Bild, weil die Leiste es beim Figurenwechsel neu setzt */
    if (g_bh.on && g_bh.state == 2 && self) {
        static const char *const dn[2] = {"_root.all_nut.all_gauge_1p.dmy_name", "_root.all_nut.all_gauge_2p.dmy_name"};
        for (int i = 0; i < 2; i++) {
            GfxVal g;
            gv_num(&g, 0.0);
            ((void (*)(void *, const char *, const char *, const char *, void *))(g_base + RVA_UI_SET))(self, BH_GAUGE_FILM,
                dn[i], "alpha", &g);
        }
        if (!g_bh.names_off) { g_bh.names_off = 1; mlog("Kampf-Anzeige: Figurennamen der Kampfleiste ausgeblendet (dmy_name alpha 0)"); }
    }
    if (g_dr.on && ++g_dr.frames % 10 == 0) dr_snapshot(); /* v65 */
    if (g_bh.on && !g_bh.hub && g_bh.state == 2 && g_nb.terms) { nb_eat_apply(); loot_step(); } /* v68 */
    stk_step(); /* v69 */
}
void nh_duel_hud_show(void *self, void *a2, void *a3, void *ret) {
    (void)self; (void)a2; (void)a3; (void)ret;
    if (g_bh.on) g_bh.want = 1;
}
void nh_duel_hud_hide(void *self, void *a2, void *a3, void *ret) {
    (void)self; (void)a2; (void)a3; (void)ret;
    if (g_bh.on) g_bh.want = 0;
}
static void nb_abort(void) {
    mlog("Ninja Battle: Kampf ohne Rueckkehr in den Hub beendet - aufgeraeumt");
    bh_free(); /* v64 */
    g_dr.on = 0; g_loot.on = 0;
    nb_surv_restore("Abbruch");
    nbi_finish("Abbruch");
    nb_props_remove();
    memset(&g_nb, 0, sizeof g_nb);
}
static void nb_slot(uint8_t *team, int k, int chara, int costume) {
    uint8_t *sl = team + k * 0x70;
    ((void (*)(void *, int, int, int, int, int, int, int))(g_base + RVA_TEAM_SLOT_SET))(
        team, k, chara, 0, *(int32_t *)(sl + 0x20), costume, *(int32_t *)(sl + 0x28), *(int32_t *)(sl + 0x08));
}
/* 0x3 Update: Kampf anfordern (1 = Auftrag gestellt) */
static int nb_battle_start(void *mgr) {
    uint8_t *gm = *(uint8_t **)(g_base + 0x21d7490), *bp = NULL, *player = NULL, *inst = NULL;
    if (!mgr || !gm || !safe_read(gm + 0x228, &bp, 8) || !bp) { mlog("Ninja Battle: keine Kampf-Tabelle (battleParam)"); return 0; }
    uint8_t *e = ((uint8_t *(*)(void *, const char *))(g_base + RVA_BP_LOOKUP))(bp, NB_TEMPLATE);
    if (!e) { mlog("Ninja Battle: Vorlage %s fehlt", NB_TEMPLATE); return 0; }
    int missions = 0;
    for (int k = 0; k < 7; k++) {
        const char *m = NULL;
        if (safe_read(e + 0x60 + 8 * k, &m, 8) && m && m[0]) missions++;
    }
    if (((int (*)(void *, int))(g_base + RVA_SCENE_INDEX))(mgr, SCENE_COMMON_BATTLE) != -1) {
        mlog("Ninja Battle: 0x15c liegt schon im Szenenstapel");
        return 0;
    }
    if (!nh_prop_create()) return 0;
    if (!((uint8_t (*)(const char *, int))(g_base + RVA_BP_TO_PARAM))(NB_TEMPLATE, missions) || !g_nh_param[1]) {
        mlog("Ninja Battle: Vorlage %s nicht uebernommen", NB_TEMPLATE);
        nb_props_remove();
        return 0;
    }
    uint8_t *p = g_nh_param[1];
    int tmpl_time = *(int32_t *)p, tmpl_type = *(int32_t *)(p + 0x594);
    uint32_t tmpl_stage = *(uint32_t *)(p + 0x590);
    *(int32_t *)p = -1;                                /* ohne Zeitlimit */
    *(uint32_t *)(p + 0x590) = nh_stage_id(NB_STAGE);
    *(int32_t *)(p + 0x594) = NB_TYPE;
    inv_load(); /* v72: Team aus der Team-Formation (Anfuehrer leer = Hub-Figur) */
    if (g_team_id[0] > 0) nb_slot(p + 0xF0, 0, g_team_id[0], g_team_cos[0]);
    else nb_slot(p + 0xF0, 0, g_hub_chara, g_hub_costume);
    nb_slot(p + 0xF0, 1, g_team_id[1], g_team_id[1] > 0 ? g_team_cos[1] : 0);
    nb_slot(p + 0xF0, 2, g_team_id[2], g_team_id[2] > 0 ? g_team_cos[2] : 0);
    for (int k = 0; k < 3; k++) /* v74: Anpassungen - ganzer Platz aus der Team-Formation */
        if (g_team_id[k] > 0 && g_team_raw_ok[k] && *(int32_t *)g_team_raw[k] == g_team_id[k]) {
            memcpy(p + 0xF0 + k * TEAM_SLOT, g_team_raw[k], TEAM_SLOT);
            /* v79: Kostuem aus den Wahl-Texten (Platz-Feld war 0) - Kostuem + abgeleitete Felder +0x18/+0x1c neu */
            if (*(int32_t *)(p + 0xF0 + k * TEAM_SLOT + 4) != g_team_cos[k]) nb_slot(p + 0xF0, k, g_team_id[k], g_team_cos[k]);
            mlog("Ninja Battle: Team-Platz %d aus der Team-Formation uebernommen (mit Anpassungen, Kostuem %d)", k,
                 *(int32_t *)(p + 0xF0 + k * TEAM_SLOT + 4));
        }
    nb_slot(p + 0x340, 0, NB_CHARA, 0);
    /* v70 Nutzer: "EXTREM STARKE NPCs haben zwei Hilfscharaktere und MITTEL STARK haben nur einen" - Rangstufe 4-7: 1,
       8-10: 2; zufaellig aus dem Herausforderer-Pool, verschieden vom Gegner */
    int nh_lvl = nb_cpu_level(g_nb.rank >= 1 && g_nb.rank <= NB_RANK_N ? g_nb.rank : 1), nh_sup = nh_lvl >= 7 ? 2 : nh_lvl >= 3 ? 1 : 0;
    int nh_supc[2] = {0, 0};
    for (int k = 0; k < nh_sup; k++) {
        int idx[NB_POOL_N], n = 0;
        for (int i = 0; i < NB_POOL_N; i++)
            if (nb_pool[i].id != NB_CHARA && nb_pool[i].id != nh_supc[0]) idx[n++] = i;
        if (n) nh_supc[k] = nb_pool[idx[nb_rand() % (unsigned)n]].id;
    }
    nb_slot(p + 0x340, 1, nh_supc[0], 0);
    nb_slot(p + 0x340, 2, nh_supc[1], 0);
    mlog("Ninja Battle: Rangstufe %d -> %d Hilfscharakter(e) %d %d", nh_lvl + 1, nh_sup, nh_supc[0], nh_supc[1]);
    nbi_setup(p); /* v62 */
    int tmpl_cpu = *(int32_t *)(p + 0x5a4);
    if (g_nb.rank >= 1 && g_nb.rank <= NB_RANK_N) *(int32_t *)(p + 0x5a4) = nb_cpu_level(g_nb.rank); /* v60 */
    mlog("Ninja Battle: Rang %d -> CPU-Staerke %d (Vorlage %d)", g_nb.rank, *(int32_t *)(p + 0x5a4), tmpl_cpu);
    mlog("Ninja Battle: Vorlage %s (%d Missionen; Zeit %d, Typ %d, Stage %08x) -> Zeit %d, Typ %d, Stage %s %08x, "
         "Spieler %d/%d, Gegner %d (+0x28 %d), +0x598/59c/5a4 = %d/%d/%d", NB_TEMPLATE, missions, tmpl_time, tmpl_type,
         tmpl_stage, *(int32_t *)p, *(int32_t *)(p + 0x594), NB_STAGE, *(uint32_t *)(p + 0x590), *(int32_t *)(p + 0xF0),
         *(int32_t *)(p + 0xF4), *(int32_t *)(p + 0x340), *(int32_t *)(p + 0x340 + 0x28), *(int32_t *)(p + 0x598),
         *(int32_t *)(p + 0x59c), *(int32_t *)(p + 0x5a4));
    /* wie 0x571420: laufende Demo-Instanz des Stand-Demo-Spielers frei */
    if (safe_read(gm + 0x238, &player, 8) && player) {
        safe_read(player + 0x20, &inst, 8);
        ((void (*)(void *))(g_base + RVA_DEMO_INST_FREE))(player);
        mlog("Ninja Battle: Demo-Instanz %p freigegeben", inst);
    }
    /* Szenen-Auftrag 0x15c mit Parameter (Ablauf wie 0x571420 / 0xdabd0) */
    void **vt = *(void ***)mgr;
    ((void (*)(void *))vt[1])(mgr);
    ((void (*)(void *))(g_base + RVA_SCENE_REQ_CLEAR))(mgr);
    uint8_t *prm = ((AllocFn)(g_base + RVA_GAME_ALLOC))(0x48, "ninjaheroes.c", __LINE__), *req = NULL;
    if (prm) {
        memset(prm, 0, 0x48);
        ((void (*)(void *))(g_base + RVA_SPARAM_CTOR))(prm);
        void *pvt = g_base + RVA_VT_SCENE_PARAM;
        memcpy(prm, &pvt, 8);
        *(int32_t *)(prm + 0x18) = -1;
        *(int32_t *)(prm + 0x24) = 1; /* Modus 1: am Ende POP mit Parameter auf die Szene darunter (0x3) */
        req = ((uint8_t *(*)(size_t, void *, int, const char *, int))(g_base + RVA_SCENE_REQ_ALLOC))(
            0x30, *(void **)((uint8_t *)mgr + 8), *((uint8_t *)mgr + 0x10), "ninjaheroes.c", __LINE__);
        if (req) {
            ((void (*)(void *))(g_base + RVA_SCENE_REQ_CTOR))(req);
            *(uint8_t **)((uint8_t *)mgr + 0x48) = req;
            ((void (*)(void *, int, void *, int))(g_base + RVA_SCENE_REQ_PARAM))(req, SCENE_COMMON_BATTLE, prm, 0);
        }
    }
    ((void (*)(void *))vt[2])(mgr);
    if (!req) { mlog("Ninja Battle: Szenen-Auftrag nicht angelegt"); nb_props_remove(); return 0; }
    nb_surv_hide(); /* v55: Kampf wie im Abenteuer ohne Survival-Verwalter (sonst haelt ihn das Ladebild fuer Survival) */
    g_nb.terms = 1; /* v60: Kampfvorgaben-Bildschirm mit Spielername, Bonus und Online-Rang */
    bh_free();
    inv_load();
    g_bh.on = g_bh_hooked; /* v64: Kampf-Anzeige mit Namen, Rang und KP */
    memset(&g_dr, 0, sizeof g_dr); g_dr.on = g_bh_hooked; /* v65: Duell-Werte fuer die Belohnung */
    memset(&g_loot, 0, sizeof g_loot); /* v68: Beute im Kampf */
    mlog("Ninja Battle: Kampf angefordert (PUSH 0x%03x mit Parameter %p, Modus 1) - %s gegen %s (%s) auf %s", SCENE_COMMON_BATTLE,
         prm, g_hub_code, NB_NAME, NB_CODE, NB_STAGE);
    return 1;
}
/* 0x3 Betreten nach dem Kampf (POP von 0x15c) */
static void nb_after_battle(uint8_t *param) {
    int v[6] = {0}, adv_res = -1;
    nb_surv_restore("Kampf vorbei");
    nbi_finish("Kampf vorbei");
    g_dr.on = 0;
    if (param) safe_read(param + 0x18, v, sizeof v);
    uint8_t *adv = ((uint8_t *(*)(void))(g_base + RVA_ADV_MGR_GET))();
    if (adv) safe_read(adv + 0x20b58, &adv_res, 4);
    mlog("Ninja Battle: Kampf vorbei - Ergebnis-Parameter +18..+2c = %d %d %d %d %d %d, Abenteuer +20b58 = %d", v[0], v[1],
         v[2], v[3], v[4], v[5], adv_res);
    bh_free(); /* v64 */
    { /* v64: eigene KP (Sieg = +0x28 1, v55) */
        int old = g_kp, lvl = nb_cpu_level(g_nb.rank >= 1 ? g_nb.rank : 1) + 1, win = v[4] == 1;
        g_kp = win ? g_kp + NB_KP_WIN_BASE + NB_KP_WIN_STEP * lvl : (g_kp > NB_KP_LOSS ? g_kp - NB_KP_LOSS : 0);
        dr_reward(win); /* v65 */
        inv_save();
        mlog("Ninja Battle: %s gegen Rangstufe %d -> KP %d -> %d (Rang %d -> %d)", win ? "Sieg" : "Niederlage", lvl, old, g_kp,
             nb_rank_of_kp(old), nb_rank_of_kp(g_kp));
    }
    nb_props_remove();
    nh_set_ui_visible("BattleModeSelectBg", 0);
    nh_set_ui_visible("ccUiCharacterSelect3DModel", 0);
    g_nb.pending = 0; g_nb.state = NB_IDLE; g_nb.fought = 1; g_nb.resume = 1; g_nb.terms = 0;
    g_area = AREA_KONOHA; g_area_next = -1; g_area_door = 1;
    nh_set_stage(NH_DEMO);
    nh_loading_start(LOADING_ICON);
    g_area_push = 1; /* 0x3 Update startet die Hub-Szene wie beim Gebietswechsel */
}

/* v60: Kampfvorgaben-Bildschirm (duel_terms, Einrichtung 0x826780). Vorschalthaken auf den AS-Aufruf 0x72c5d0 (HOOK_SKIP);
   die Aufrufstelle erkennt der Haken an der Ruecksprungadresse:
     0x82990b SetOpponentTitle (in 0x8296c0, dunkle Leiste "w") -> eigene Angaben statt des Originals:
       "Besiege <Spieler>!" (nativ "Besiege <var 1>!", CRC 3884768101), Bonus-Zeile 0 (SetupRewardConditions: Text
       "1 <Figur> Karte von 40", Karten-Symbol "card" aus icon_item, Kaestchen leer, ohne Zahl), Zeile 1 aus, Buchstaben-Rang
       mc_rate aus (SetRankVisibility false) und an seiner Stelle der Online-Rang nh_rank (nut_rank_icon aus icon_rank_bp,
       lose duel_terms.gfx von build_duel_terms_gfx.py) mit setRank(Rang).
     0x8271aa SetRank (Buchstabe s/a/b/c/d) -> im Ninja Battle uebersprungen.
     0x826a5d HideBonus -> ausserhalb Ninja Battles laeuft alles normal, nur nh_rank wird ausgeblendet.
   Rueckgabewert der Original-Funktion wird an allen drei Stellen nicht benutzt (danach nop). */
#define DT_OBJ        "_root.all_nut.all_win"
#define DT_RANK_OBJ   "_root.all_nut.all_win.mc_win.nh_rank"
#define RVA_DT_RET_HIDEBONUS 0x826a62
#define RVA_DT_RET_RANK      0x8271af
#define RVA_DT_RET_TITLE     0x829910
#define RVA_DT_RET_BCOND     0x827290 /* v68: SetupBattleCondition-Schleife 0x82728b (3 leere Zeilen) */
#define RVA_DT_RET_COND      0x82703e /* v62: SetConditionTitle 0x827039, laeuft immer (Titel nur mit Gegnerdaten +0x270) */
static const uint8_t ORIG_UI_INVOKE[5] = {0x48, 0x89, 0x5c, 0x24, 0x08}; /* mov [rsp+8], rbx */
static int dt_site_ok(uintptr_t ret_rva) { /* call rel32 auf 0x72c5d0 direkt vor der Ruecksprungadresse */
    int32_t rel;
    memcpy(&rel, g_base + ret_rva - 4, 4);
    return g_base[ret_rva - 5] == 0xe8 && (uintptr_t)((intptr_t)ret_rva + rel) == RVA_UI_INVOKE;
}
static void dt_call(void *ui, const char *path, const char *obj, const char *fn, GfxVal *a, int n) {
    GfxVal r;
    gv(&r, 0);
    ((void (*)(void *, const char *, const char *, const char *, void *, void *, int))(g_base + RVA_UI_INVOKE))(
        ui, path, obj, fn, &r, a, n);
    gv_free(&r);
}
static void dt_rank_visible(void *ui, const char *path, int on) {
    GfxVal v;
    gv_bool(&v, on);
    ((void (*)(void *, const char *, const char *, const char *, void *))(g_base + RVA_UI_SET))(ui, path, DT_RANK_OBJ,
                                                                                                "visible", &v);
}
/* v63: VS-Bilder wie 0x829380 (nur mit Gegnerdaten): SetIcons(3er-Team?, Bild 1, Bild 2, Bild 3) laedt
   ../charicon_vs/vs_<Name>.xfbin; Name aus 0x598420([Spiel+0x20], Figur, Kostuem) (z. B. "ssk1", wie 0x826400) */
#define RVA_CHAR_ICON_NAME 0x598420
static const char *dt_icon(int chara, int costume) {
    uint8_t *gm = *(uint8_t **)(g_base + 0x21d7490);
    void *mgr = NULL;
    if (!gm || !safe_read(gm + 0x20, &mgr, 8) || !mgr) return "unk1";
    const char *s = ((const char *(*)(void *, int, int))(g_base + RVA_CHAR_ICON_NAME))(mgr, chara, costume);
    char c;
    return s && safe_read(s, &c, 1) && c ? s : "unk1";
}
static void dt_fill(void *ui, const char *path) {
    static char title[64], bonus[64];
    int rank = g_nb.rank >= 1 && g_nb.rank <= NB_RANK_N ? g_nb.rank : 1;
    snprintf(title, sizeof title, "Besiege %s!", nh_names[g_nb.name % NH_NAME_N]);
    snprintf(bonus, sizeof bonus, "1 %s Karte von 40", NB_NAME);
    GfxVal a[7];
    gv_str(&a[0], title);
    dt_call(ui, path, DT_OBJ, "SetOpponentTitle", a, 1);
    { /* v68: Box unter VS = gegessene Items des Gegners (SetupBattleCondition(Zeile, Text), 3 Zeilen) */
        static char cl[3][200];
        int num = 0;
        for (int k = 0; k < NB_EAT_N && num < 3; k++)
            if (g_nb.eat & (1 << k)) { nb_eat_line(k, num + 1, cl[num], sizeof cl[num]); num++; }
        if (!num) snprintf(cl[num++], sizeof cl[0], "Keine");
        for (int r = 0; r < 3; r++) {
            gv_num(&a[0], r); gv_str(&a[1], r < num ? cl[r] : "");
            dt_call(ui, path, DT_OBJ, "SetupBattleCondition", a, 2);
        }
        for (int r = 0; r < num; r++) mlog("Kampfvorgaben: Bedingung %d '%s'", r, cl[r]);
    }
    gv_num(&a[0], 0); gv_str(&a[1], bonus); gv_str(&a[2], ""); gv_str(&a[3], "card");
    gv_bool(&a[4], 0); gv_bool(&a[5], 0); gv_str(&a[6], "");
    dt_call(ui, path, DT_OBJ, "SetupRewardConditions", a, 7);
    gv_num(&a[0], 1); gv_bool(&a[1], 0);
    dt_call(ui, path, DT_OBJ, "SetVisiblityBar", a, 2);
    gv_bool(&a[0], 0);
    dt_call(ui, path, DT_OBJ, "SetRankVisibility", a, 1);
    dt_rank_visible(ui, path, 1);
    gv_num(&a[0], rank);
    dt_call(ui, path, DT_RANK_OBJ, "setRank", a, 1);
    const char *i1 = dt_icon(g_hub_chara, g_hub_costume), *i2 = dt_icon(NB_CHARA, 0);
    gv_bool(&a[0], 0); gv_str(&a[1], i1); gv_str(&a[2], i2); gv_str(&a[3], "");
    dt_call(ui, path, DT_OBJ, "SetIcons", a, 4);
    for (int k = 0; k < 2; k++) /* v63 Diagnose (Test v62: Yagura 74 angefordert, Kampf zeigte Roshi) */
        if (g_nh_param[k])
            mlog("Kampfvorgaben: Eigenschaft %d Team 1 Figur %d/%d, Team 2 Figur %d/%d (+0x28 %d)", k,
                 *(int32_t *)(g_nh_param[k] + 0xF0), *(int32_t *)(g_nh_param[k] + 0xF4),
                 *(int32_t *)(g_nh_param[k] + 0x340), *(int32_t *)(g_nh_param[k] + 0x344),
                 *(int32_t *)(g_nh_param[k] + 0x340 + 0x28));
    mlog("Kampfvorgaben: VS-Bilder vs_%s / vs_%s", i1, i2);
    mlog("Kampfvorgaben: '%s', Bonus '%s', Online-Rang %d (Rangstufe %d/10)", title, bonus, rank, nb_cpu_level(rank) + 1);
}
/* v62 (Test v61): im Ninja Battle fehlen die Gegnerdaten (+0x270) -> 0x8296c0 ruft SetOpponentTitle nie auf, SetRank
   auch nicht. Gefuellt wird deshalb an SetConditionTitle ("Bonusvoraussetzungen", laeuft immer; Original laeuft danach
   normal weiter). Kommt der Titel doch noch (mit Gegnerdaten), wird er uebersprungen. */
int nh_ui_invoke(void *ui, const char *path, const char *obj, uint8_t *ret) {
    (void)obj;
    if (ret == g_base + RVA_LOOT_RET_EFF) { loot_eff(ui, path); return 0; } /* v68 Beute */
    if (ret == g_base + RVA_PAL_RET_NUM1 || ret == g_base + RVA_PAL_RET_NUM2) { /* v69 Werkzeug-Anzahl */
        int team = obj && strstr(obj, "_2p") ? 1 : 0;
        stk_write(ui, team);
        return 0;
    }
    if (ret != g_base + RVA_DT_RET_TITLE && ret != g_base + RVA_DT_RET_RANK && ret != g_base + RVA_DT_RET_HIDEBONUS &&
        ret != g_base + RVA_DT_RET_COND && ret != g_base + RVA_DT_RET_BCOND) return 0;
    if (!g_nb.terms) { /* anderer Modus: Original, nur unser Rang-Symbol aus */
        dt_rank_visible(ui, path, 0);
        return 0;
    }
    if (ret == g_base + RVA_DT_RET_HIDEBONUS) return 0;
    if (ret == g_base + RVA_DT_RET_BCOND) return 1; /* v68: unsere Zeilen bleiben */
    if (ret == g_base + RVA_DT_RET_RANK || ret == g_base + RVA_DT_RET_TITLE) return 1; /* Buchstaben-Rang / Titel: unsere */
    dt_fill(ui, path);
    return 0;
}

static void fl_step(uint8_t *scene) {
    if (!g_fl.inited) fl_reset(); /* falls Zustand 0 (Load) nicht gesehen wurde */
    mm_request();
    demo_noskip();
    if (g_fl.leaving) { /* Ausblenden laeuft -> nach 32 Bildern Szene nativ beenden */
        if (g_fl.leave_frames == 0) { hx_clear("Hub verlassen"); fl_aura(0); pose_glow(0); op_hide_all("Hub-Szene endet"); } /* v81/v82: vor ccDeleteCast; v88 */
        if (++g_fl.leave_frames == 32) {
            *(int32_t *)(scene + 0x128 + 0x54) = 2;
            *(int32_t *)(scene + 0x128 + 0x64) = 1;
            mlog("Ninja Heroes: %s - 0x14a -> End",
                 g_nb.pending ? "Ninja Battle" : g_tf.pending ? "Team-Formation" : g_area_next >= 0 ? "Gebietswechsel" : "Hub verlassen");
        }
        return;
    }
    if (++g_fl.frames == 1) { /* v48: Musik mit dem Einblenden (v49: laeuft beim Gebietswechsel weiter) */
        bgm_play();
        hx_scene(); /* v81 */
        g_pose.st = 0; /* v82 */
        g_aura.made = 0; /* v82: Stage neu - altes Anm-Objekt ist weg */
        g_pglow.made = 0; /* v85 */
        tv_scene();       /* v85 */
        if (g_area_door) nh_loading_end_if_active(); /* v49: Lade-Symbol des Gebietswechsels */
    }
    nb_world_step(); /* v64: bis zu 5 Herausforderer springen ein/weg, Leuchten + !-Zeichen */
    op_step(1, g_area == AREA_KONOHA && !g_fl.leaving); /* v88: Online-Hub */
    hx_step();       /* v81: Farbe + Zubehoer der Hub-Figur */
    if (g_fl.frames < 75) { /* Skript: Aufbau + 60 Bilder Einblenden */
        if (g_area_door) fl_place();
        if (g_fl.frames >= WK_START && g_area == AREA_KONOHA) wk_step(); /* v45: Bewohner laufen schon beim Einblenden */
        return;
    }
    if (!g_fl.active) {
        float g = 0;
        g_fl.active = 1;
        g_nb.resume = 0; /* v54: Rueckkehr-Stelle verbraucht */
        mlog("Ninja Heroes: Freilauf aktiv (%s) - %s, Storm-4-Kollision: Boden %s (z=%.1f)", g_hub_code,
             g_area == AREA_SHOP ? "Bandai-Warenhaus" : "Konoha komplett",
             col_ground(g_fl.x, g_fl.y, g_fl.z + COL_STEP_UP, &g) ? "ok" : "FEHLT", g);
        nh_log_stage_slots("Freilauf-Start");
    }
    if (g_area == AREA_KONOHA) wk_step(); /* v45: laufende Bewohner (auch bei offenem Menue); v49: nicht im Laden */
    /* v49: Minimap im Laden = Konoha-Karte mit dem Laden-Eingang */
    float mmx = g_area == AREA_SHOP ? NH_DOOR_KONOHA_TO_X : g_fl.x, mmy = g_area == AREA_SHOP ? NH_DOOR_KONOHA_TO_Y : g_fl.y;
    int shop = sh_step();                /* v51: Bandai-Warenhaus (1 Sprechfenster, 2 Ladenmenue) */
    int nb = (shop || g_tv.state) ? 0 : nb_step(); /* v54: Ninja Battle (1 Ja/Nein offen); v85: nicht waehrend der Wache */
    if (!shop && !nb) nb = tv_step(g_fl.frames); /* v85: Reise-NPC (1 Gespraech) - wie ein Ja/Nein behandelt */
    else if (g_area == AREA_KONOHA && g_fl.frames >= WK_START && nb_fx_ok()) tv_place();
    int menu = (shop || nb) ? 0 : st_step();
    int ui_open = menu == 1 || shop == 2;
    pl_frame(ui_open); /* v68 */
    nh_menu_fx(ui_open); /* v44: Unschaerfe + Kopfzeile */
    mm_menu(ui_open);    /* v46: Minimap bei offenem Menue zu */
    hud_step(ui_open);   /* v46: Lebens-/Chakra-Anzeige */
    np_step(ui_open || nb); /* v58: Namensschilder der Herausforderer */
    g_nb_pause = ui_open || nb || shop; /* v64: Uhren der Herausforderer stehen */
    if (menu == 1 || shop || nb) { /* Startmenue/Laden/Ja-Nein offen: Figur steht, Kamera/Minimap laufen weiter */
        if (g_fl.moving) { fl_anim(0); g_fl.moving = 0; }
        if (g_pose.st) { pose_stop("Menue"); fl_anim(0); } /* v82 */
        fl_chakra(0);
        fl_aura(0); /* v82 */
        pose_glow(0); /* v85 */
        fl_camera();
        mm_update(g_fl.active, mmx, mmy, g_fl.yaw);
        return;
    }
    float ix = 0, iy = 0, cam = 0, tilt = 0;
    int walk = 0, sprint_in = 0, leave = menu == 2, pose_in = 0;
    if (fl_focus()) {
        if (key('W') || key(VK_UP)) iy += 1;
        if (key('S') || key(VK_DOWN)) iy -= 1;
        if (key('D') || key(VK_RIGHT)) ix += 1;
        if (key('A') || key(VK_LEFT)) ix -= 1;
        if (key('Q')) cam += 1;
        if (key('E')) cam -= 1;
        if (key('R')) tilt -= 1; /* v82: nach oben schauen */
        if (key('F')) tilt += 1; /* v82: nach unten schauen */
        walk = key(VK_SHIFT);
        sprint_in = key(VK_CONTROL); /* v46: Tastatur-Sprint (Controller: R2) */
        /* v82: Backspace (= Select) fuehrt nicht mehr ins Hauptmenue (Startmenue -> Select -> Ja/Nein bleibt) */
        pose_in |= key('T'); /* v82: Siegerpose */
        { /* F9: Position markieren (z. B. fehlendes Gebaeude melden) */
            static int f9;
            int k9 = key(VK_F9);
            if (k9 && !f9) mlog("MARKIERUNG F9: Position (%.0f, %.0f, %.0f), Figur-Blick %.0f, Kamera-Blick %.0f",
                                g_fl.x, g_fl.y, g_fl.z, g_fl.yaw, g_fl.cam_yaw);
            f9 = k9;
        }
    }
    if (!p_get_state) load_real_xinput();
    NhPad pad;
    memset(&pad, 0, sizeof pad);
    if (p_get_state && p_get_state(0, &pad) == ERROR_SUCCESS) {
        float lx = pad.lx / 32767.0f, ly = pad.ly / 32767.0f, rx = pad.rx / 32767.0f;
        float m = sqrtf(lx * lx + ly * ly);
        if (m > 0.25f) { ix += lx; iy += ly; if (m < 0.6f) walk = 1; }
        if (rx > 0.25f || rx < -0.25f) cam -= rx;
        float ry = pad.ry / 32767.0f; /* v82: hoch = nach oben schauen */
        if (ry > 0.25f || ry < -0.25f) tilt -= ry;
        if (pad.rt > 30) sprint_in = 1; /* v46: R2 = Sprint (XINPUT_GAMEPAD_TRIGGER_THRESHOLD) */
        if (pad.buttons & 0x8000) pose_in = 1; /* v82: XINPUT_GAMEPAD_Y (Dreieck) = Siegerpose; Back fuehrt nicht mehr hinaus */
    }
    if (leave) {
        g_fl.leaving = 1;
        bgm_stop(); /* v48 */
        ((void (*)(int, int, float, float))(g_base + 0x5c3080))((int)0xFF000000u, 30, 0.0f, 1.0f);
        mlog("Ninja Heroes: Hub verlassen angefordert - ausblenden");
        return;
    }
    if (g_area == AREA_SHOP) cam = 0.0f; /* v50: Laden-Kamera steht fest in der Ecke (Blick folgt der Figur) */
    g_fl.cam_yaw = fl_angdiff(g_fl.cam_yaw + cam * 2.5f, 0.0f);
    if (g_area != AREA_SHOP) { /* v82 */
        g_fl.cam_pitch += tilt * FL_CAM_PITCH_SPD;
        if (g_fl.cam_pitch < FL_CAM_PITCH_MIN) g_fl.cam_pitch = FL_CAM_PITCH_MIN;
        if (g_fl.cam_pitch > FL_CAM_PITCH_MAX) g_fl.cam_pitch = FL_CAM_PITCH_MAX;
    }
    float len = sqrtf(ix * ix + iy * iy);
    int moving = len > 0.01f;
    int sprint = sprint_in && !g_fl.ck_lock && g_fl.chakra > 0.0f; /* v46: Sprint geht vor Gehen */
    float px = g_fl.x, py = g_fl.y, pz = g_fl.z, pyaw = g_fl.yaw, dx = 0, dy = 0, sp = 0;
    if (moving) {
        ix /= len; iy /= len;
        float r = g_fl.cam_yaw * FL_PI / 180.0f;
        float mx = cosf(r) * iy + sinf(r) * ix, my = sinf(r) * iy - cosf(r) * ix;
        sp = sprint ? fl_sprint_speed() : walk ? FL_WALK : FL_RUN; /* v46: Gehen hat jetzt eine eigene Animation */
        dx = mx * sp; dy = my * sp;
        float mang = atan2f(my, mx) * 180.0f / FL_PI; /* Laufrichtung */
        float d = fl_angdiff(mang, g_fl.yaw);
        if (d > FL_TURN) d = FL_TURN;
        if (d < -FL_TURN) d = -FL_TURN;
        g_fl.yaw = fl_angdiff(g_fl.yaw + d, 0.0f);
        if (cam == 0.0f && g_area == AREA_KONOHA) { /* Kamera dreht beim Vorwaertslaufen langsam hinter die Figur (seitwaerts/rueckwaerts nicht,
                              sonst liefe die Figur bei gehaltenem Links/Rechts im Kreis) */
            float cd = fl_angdiff(mang, g_fl.cam_yaw);
            if (cd > -50.0f && cd < 50.0f) g_fl.cam_yaw = fl_angdiff(g_fl.cam_yaw + cd * FL_CAM_FOLLOW, 0.0f);
        }
    }
    col_move(&g_fl.x, &g_fl.y, &g_fl.z, &g_fl.vz, dx, dy);
    if (nb_blocks(px, py, g_fl.x, g_fl.y)) { g_fl.x = px; g_fl.y = py; g_fl.z = pz; } /* v54 */
    if (g_fl.x != px || g_fl.y != py || g_fl.z != pz)
        ((void (*)(const char *, float, float, float, int, int))(g_base + 0x5b9c90))(g_hub_code, g_fl.x, g_fl.y, g_fl.z, 0, 0);
    if (g_fl.yaw != pyaw)
        ((void (*)(const char *, float, float, float, int, int))(g_base + 0x5b9e10))(g_hub_code, 0, 0, g_fl.yaw, 0, 0);
    /* Animation: rennen solange es vorangeht (>= 20 % Tempo, wie Gleit-Schwelle in col_move); an der Wand nach
       8 Bildern Stillstand -> stehen */
    float mdx = g_fl.x - px, mdy = g_fl.y - py;
    int went = mdx * mdx + mdy * mdy >= 0.04f * sp * sp;
    if (!moving || went) g_fl.blocked = 0; else g_fl.blocked++;
    int state = (moving && g_fl.blocked < 8) ? (sprint ? 3 : walk ? 1 : 2) : 0;
    { /* v82: Siegerpose (Dreieck-Flanke) */
        int edge = pose_in && !g_pose.prev;
        g_pose.prev = pose_in;
        if (pose_step(edge, state == 0 && !moving) < 0) fl_anim(0);
        pose_glow(g_pose.st != 0); /* v85 */
    }
    if (state != g_fl.moving) { fl_anim(state); g_fl.moving = state; }
    fl_chakra(state == 3); /* Chakra nur bei echtem Sprint (nicht an der Wand) */
    fl_aura(state == 3);   /* v82: Chakra-Sprint-Aura */
    if (fl_door()) return; /* v49: Laden-Eingang / -Ausgang */
    fl_camera();
    if (g_area == AREA_KONOHA) { mmx = g_fl.x; mmy = g_fl.y; }
    mm_update(g_fl.active, mmx, mmy, g_fl.yaw);
    if (g_fl.frames % 600 == 0) {
        int64_t now = fl_qpc();
        double fps = g_fl.fps_t ? 600.0 * fl_qpf() / (double)(now - g_fl.fps_t) : 0.0;
        g_fl.fps_t = now;
        mlog("Freilauf: Position (%.0f, %.0f, %.0f), Blick %.0f, Kamera %.0f/%.0f cm, %.1f Bilder/s, Chakra %.2f%s",
             g_fl.x, g_fl.y, g_fl.z, g_fl.yaw, g_fl.cam_yaw, g_fl.cam_cur, fps, g_fl.chakra, g_fl.ck_lock ? " (gesperrt)" : "");
    }
}

void nh_demo_update(uint8_t *scene, void *a2, void *a3, void *ret) {
    (void)a2; (void)a3; (void)ret;
    if (g_nh_stage != NH_DEMO || g_demo_end_sent || !scene) return;
    int st = -1;
    safe_read(scene + 0x128 + 0x50, &st, 4);
    static int last = -9;
    if (st != last) { mlog("Diagnose: 0x14a Zustand %d (0 Load, 1 Exec, 2 End)", st); last = st; if (st == 0) { fl_reset(); mm_request(); } }
    if (st == 1) fl_step(scene);
    if (st != 2) return;
    g_demo_end_sent = 1;
    g_fl.inited = 0;
    if (g_area_next >= 0) { /* v49: Tuer - 0x14a schliesst sich selbst, nh_bms_onenter startet das andere Gebiet */
        mlog("Ninja Heroes: Hub-Szene beendet (Zustand End) fuer den Gebietswechsel");
        return;
    }
    if (g_nb.pending == 1) { /* v54: Ninja Battle - wie Hub-Verlassen (Stage leeren), 0x14a schliesst sich selbst */
        mlog("Ninja Heroes: Hub-Szene beendet (Zustand End) fuer den Ninja-Battle-Kampf");
        nb_free_ui();
        sh_free();
        st_close();
        hud_free();
        np_free(); /* v58 */
        mm_free();
        ((void (*)(void))(g_base + RVA_CLEAR_STAGE))(); /* ccClearStage wie am Ende nativer Szenen */
        mlog("Ninja Heroes: Stage geleert (ccClearStage)");
        return;
    }
    mlog("Ninja Heroes: Hub-Szene beendet (Zustand End)");
    op_leave("Hub verlassen"); /* v88 */
    nh_log_stage_slots("Ende, vor ccClearStage");
    sh_free(); /* v51: vor ccClearStage (Sprechfenster gehoert zur Stand-Demo) */
    st_close();
    hud_free();
    np_free(); /* v58 */
    mm_free();
    ((void (*)(void))(g_base + 0x5c4df0))(); /* ccClearStage wie am Ende nativer Szenen */
    mlog("Ninja Heroes: Stage geleert (ccClearStage)");
    nh_demo_prop_remove();
    void *mgr = *(void **)(g_base + RVA_SCENE_MGR_PTR);
    if (mgr && ((int (*)(void *, int))(g_base + RVA_SCENE_IN_STACK))(mgr, SCENE_GAME_MODE_SELECT)) {
        ((void (*)(void *, int))(g_base + RVA_SCENE_BACK))(mgr, SCENE_GAME_MODE_SELECT);
        mlog("Ninja Heroes: zurueck ins Hauptmenue (POP BIS 0x007)");
    } else {
        mlog("Ninja Heroes: Hauptmenue nicht im Stapel");
    }
    nh_set_stage(NH_OFF);
}

/* ---- Diagnose Hub-Szene: wer schliesst 0x14a? ---- */
void nh_diag_pop(void *mgr, void *a2, void *a3, void *ret) {
    (void)mgr; (void)a2; (void)a3;
    mlog("Szene  POP      (eine Ebene, 0x109e330)                     (von exe+%llx)",
         (unsigned long long)((uint8_t *)ret - g_base));
}
void nh_diag_charsel_pop(void *mgr, uint8_t *param, void *a3, void *ret) {
    (void)mgr; (void)a3;
    int v = -1;
    if (param) safe_read(param + 0x18, &v, 4);
    mlog("Szene  POP      0x149 mit Param +0x18 = %d (von exe+%llx)", v, (unsigned long long)((uint8_t *)ret - g_base));
}
void nh_diag_demo_load(void *sm, void *a2, void *a3, void *ret) {
    (void)a2; (void)a3; (void)ret;
    mlog("Diagnose: 0x14a Load betreten (ZM %p)", sm);
}
void nh_diag_stage_load(uint8_t *scene, void *a2, void *a3, void *ret) {
    (void)a2; (void)a3; (void)ret;
    static int last = -9;
    int st = -1, en = -1;
    if (scene) { safe_read(scene + 0x178, &st, 4); safe_read(scene + 0x190, &en, 4); }
    if (st != last) { mlog("Diagnose: 0x153 Zustand %d (Steuerung aktiv %d)", st, en); last = st; }
    /* Worauf wartet 0x153-Load (Steuerung 0x1da8d0 -> 0x607230(lader))? Jede Bedingung einzeln, 1x pro Sekunde */
    static DWORD lastlog;
    /* Sicherung: haengt das Gebiet-Laden im Hub-Ablauf > 45 s, zurueck ins Hauptmenue statt Endlos-Ladebildschirm */
    static DWORD load_start;
    if (st == 0 && last == 0 && !load_start) load_start = GetTickCount();
    if (st != 0) load_start = 0;
    if (st == 0 && load_start && g_nh_stage == NH_DEMO && GetTickCount() - load_start > 45000) {
        load_start = 0;
        mlog("Ninja Heroes: Gebiet laedt nicht (45 s) - zurueck ins Hauptmenue");
        g_demo_end_sent = 1;
        nh_demo_prop_remove();
        void *mgr = *(void **)(g_base + RVA_SCENE_MGR_PTR);
        nh_set_stage(NH_OFF);
        if (mgr && ((int (*)(void *, int))(g_base + RVA_SCENE_IN_STACK))(mgr, SCENE_GAME_MODE_SELECT))
            ((void (*)(void *, int))(g_base + RVA_SCENE_BACK))(mgr, SCENE_GAME_MODE_SELECT);
        return;
    }
    if (st != 0 || GetTickCount() - lastlog < 1000) return;
    lastlog = GetTickCount();
    uint8_t *gm = *(uint8_t **)(g_base + 0x21d7490), *player = NULL;
    if (!gm || !safe_read(gm + 0x238, &player, 8) || !player) { mlog("Diagnose 0x153: kein Demo-Spieler"); return; }
    uint8_t *ld = ((uint8_t *(*)(void *))(g_base + 0x607e90))(player);
    if (!ld) { mlog("Diagnose 0x153: kein Lader (0x607e90)"); return; }
    int (*lready)(void *) = (int (*)(void *))(g_base + 0x127ca80);
    int c1 = lready(ld + 0x18), c3 = lready(ld + 0x58);
    int c2 = ((int (*)(void *))(g_base + 0x10b2ab0))(ld + 0xb0);
    void *net = *(void **)(g_base + 0x21c8ca0);
    int c4 = ((int (*)(void *))(g_base + 0x936c60))(net);
    int flag = -1, c5 = 1, c6 = 1;
    safe_read(ld + 0xac, &flag, 4);
    uint8_t *som = ((uint8_t *(*)(void))(g_base + 0x58b570))();
    if (flag && som) {
        void *x = NULL;
        safe_read(som + 0x20, &x, 8);
        if (x) c5 = ((int (*)(void *))(g_base + 0x735700))(x);
    }
    if (som) c6 = ((int (*)(void *))(g_base + 0x51c3f0))(som);
    int all = ((int (*)(void *))(g_base + 0x607230))(ld);
    mlog("Diagnose 0x153 wartet: Lader+18=%d +b0=%d +58=%d 0x936c60=%d [+ac=%d] 0x735700=%d 0x51c3f0=%d (Obj %p) => %d",
         c1, c2, c3, c4, flag, c5, c6, som, all);
}

/* 0x149 Betreten (0x679330): im Ninja-Heroes-Ablauf Hintergrund einblenden (vor Load/FadeIn der Auswahl) */
void diag0(void *c) {
    diag_hit(0, c);
    if (g_nh_stage == NH_CHARSEL) { nh_loading_end_if_active(); nh_show_charsel_bg(); }
}
void diag1(void *c) { diag_hit(1, c); }
void diag2(void *c) { diag_hit(2, c); }
void diag3(void *c) { diag_hit(3, c); }
void diag4(void *c) { diag_hit(4, c); }
void diag5(void *c) { diag_hit(5, c); }
static void *const DIAG_FN[DIAG_N] = {(void *)diag0, (void *)diag1, (void *)diag2,
                                      (void *)diag3, (void *)diag4, (void *)diag5};
static volatile int g_nh_charsel_active_diag;
static void *volatile g_bms_scene; /* ccSceneBattleModeSelect waehrend Ninja Heroes (nur Diagnose) */
static DWORD WINAPI diag_thread(LPVOID unused) {
    (void)unused;
    for (;;) {
        Sleep(1000);
        if (g_nh_stage != NH_BMS && !g_nh_charsel_active_diag) continue;
        uint8_t *sc = g_cs_scene, *sm = NULL, *bsc = g_bms_scene, *bsm = NULL;
        int st[3] = {-9, -9, -9}, bst[3] = {-9, -9, -9}, b7c[3] = {-9, -9, -9};
        if (sc && safe_read(sc + 0x128, &sm, 8) && sm) { safe_read(sm + 0x50, st, 12); }
        if (bsc && safe_read(bsc + 0x128, &bsm, 8) && bsm) { safe_read(bsm + 0x50, bst, 12); safe_read(bsm + 0x7c, b7c, 12); }
        mlog("Waechter [%s]: 0x3 Szene %p Zustand %d/%d/%d (+7c/80/84 = %d/%d/%d)", NH_STAGE_NAMES[g_nh_stage],
             bsc, bst[0], bst[1], bst[2], b7c[0], b7c[1], b7c[2]);
        if (g_nh_charsel_active_diag)
            mlog("Waechter: 0x149 betreten=%ld vf4=%ld Load=%ld SelBetr=%ld SelSteu=%ld FadeOut=%ld | Szene %p Zustand %d/%d/%d",
                 g_diag_count[0], g_diag_count[1], g_diag_count[2], g_diag_count[3], g_diag_count[4],
                 g_diag_count[5], sc, st[0], st[1], st[2]);
    }
    return 0;
}
static int hook_prefix(uintptr_t rva, const uint8_t *orig, size_t len, void *handler, const char *name);
static void install_diag(void) {
    for (size_t k = 0; k < DIAG_N; k++) {
        uint8_t *site = g_base + DIAG_SITES[k].rva;
        size_t len = (site[0] == 0x40 && site[1] == 0x53) ? 6 : 5; /* push rbx; sub rsp,0x20 | mov [rsp+0x10],rbx */
        uint8_t orig[6];
        memcpy(orig, site, len);
        static const uint8_t A[5] = {0x48, 0x89, 0x5c, 0x24, 0x10}, B[6] = {0x40, 0x53, 0x48, 0x83, 0xec, 0x20};
        if (memcmp(orig, len == 5 ? A : B, len) != 0) { mlog("Diagnose: %s passt nicht", DIAG_SITES[k].name); continue; }
        hook_prefix(DIAG_SITES[k].rva, orig, len, DIAG_FN[k], DIAG_SITES[k].name);
    }
    CreateThread(NULL, 0, diag_thread, NULL, 0, NULL);
}

/* PUSH-Haken (0x109e840, Rueckgabe ersetzt die Szenen-ID) */
int nh_scene_change(void *mgr, int id, void *a3, void *ret) {
    (void)mgr; (void)a3;
    mlog("Szene  PUSH     0x%03x %-40s (von exe+%llx)", id, scene_name(id), (unsigned long long)((uint8_t *)ret - g_base));
    if (id == NH_SCENE_CHARSEL && g_nh_stage == NH_OFF) dump_battle_params("vorAuswahl"); /* Besondere Geschichte */
    if (id == 0x15e) dump_battle_params("nachAuswahl");
    if (id == 0x15f) dump_battle_params("vorKampf");
    if (g_nh_stage == NH_ARMED) {
        /* Hauptmenue stapelt nach Animation + Abblende die Besondere-Geschichte-Wurzel -> Freier-Kampf-Szene */
        if (id == SCENE_EPISODE_BOARD_ROOT) {
            nh_set_stage(NH_BMS);
            mlog("Ninja Heroes: 0x%03x -> 0x%03x %s", id, SCENE_BATTLE_MODE_SELECT, scene_name(SCENE_BATTLE_MODE_SELECT));
            return SCENE_BATTLE_MODE_SELECT;
        }
        mlog("Ninja Heroes: unerwartete Szene nach Bestaetigen - abgebrochen");
        nh_set_stage(NH_OFF);
        return id;
    }
    if (g_nh_stage == NH_BMS && (id == SCENE_FREE_BATTLE_ROOT || id == SCENE_PRACTICE_ROOT)) {
        /* 0x3 fordert im direkten Weg (Load-Verlassen) ihre Unterszene an -> Ninja-Heroes-Auswahl stattdessen */
        if (!nh_install_kid_roster()) { nh_set_stage(NH_OFF); return id; }
        if (!nh_prop_create()) { nh_restore_roster(); nh_set_stage(NH_OFF); return id; }
        nh_set_stage(NH_CHARSEL);
        g_nh_charsel_active_diag = 1;
        dump_battle_params("NH_vorAuswahl");
        mlog("Ninja Heroes: Unterszene 0x%03x -> 0x%03x %s (auf 0x003)", id, NH_SCENE_CHARSEL,
             scene_name(NH_SCENE_CHARSEL));
        return NH_SCENE_CHARSEL;
    }
    return id;
}
void nh_scene_push(void *mgr, int id, void *a3, void *ret) {
    (void)mgr; (void)a3;
    mlog("Szene  ERSETZEN 0x%03x %-40s (von exe+%llx)", id, scene_name(id), (unsigned long long)((uint8_t *)ret - g_base));
}
void nh_scene_push_log(void *mgr, int id, void *a3, void *ret) { /* nur wenn der Ninja-Heroes-Ablauf aus ist */
    (void)mgr; (void)a3;
    mlog("Szene  PUSH     0x%03x %-40s (von exe+%llx)", id, scene_name(id), (unsigned long long)((uint8_t *)ret - g_base));
}
void nh_scene_back(void *mgr, int id, void *a3, void *ret) {
    (void)mgr; (void)a3;
    mlog("Szene  POP BIS  0x%03x %-40s (von exe+%llx)", id, scene_name(id), (unsigned long long)((uint8_t *)ret - g_base));
}

/* ---- ccSceneBattleModeSelect (0x3) im Ninja-Heroes-Ablauf ----
   Betreten 0x877d10 (Vtable-Platz 6, (Szene, Param)): Param +8 Auftragstyp (1 PUSH, 2 POP, 3 POP BIS),
   +0xC vorherige Szene. Setzt Hintergrund-Modus 2 (0x877dc1..0x877e31), startet die Zustandsmaschine
   [Szene+0x128] bei Load, legt BG-UI und (nur Typ 1) 3D-Modell an.
   Load-Verlassen 0x876e50 (rcx = Zustandsmaschine): +0x7c != 0 -> PUSH 0x175 (+0x80 != 0) bzw. 0x18b, und
   fadeIn ueberspringt Blende + Freier-Kampf-Menue (nativ im Netzwerk-Fall 0x6d). */
#define RVA_BMS_ONENTER        0x877d10
#define RVA_BMS_LOAD_CTRL      0x876d10 /* Load-Steuerung: +0x7c == 0 und keine Buehne -> Buehne neu anlegen */
#define RVA_BMS_HEADER         0x877024 /* fadeIn: mov edx,0x16 vor Anlegen des Kopfes "Freier Kampf" (xcmn_header) */
#define RVA_BMS_HEADER_CONT    0x877029
#define RVA_BMS_HEADER_SKIP    0x8771c4 /* wie nativ in Netzwerk-Lobbys: kein Kopf */
#define RVA_BMS_BGSWITCH       0x877dc1 /* mov rcx, [0x21d7608] vor "Hintergrund-Modus 2 erzwingen" */
#define RVA_BMS_BGSWITCH_CONT  0x877dc8
#define RVA_BMS_BGSWITCH_SKIP  0x877e31
#define RVA_BG_MGR_PTR         0x21d7608
static const uint8_t ORIG_BMS_ONENTER[5] = {0x48, 0x89, 0x5c, 0x24, 0x18};             /* mov [rsp+0x18], rbx */
static const uint8_t ORIG_BMS_LOAD_CTRL[5] = {0x48, 0x89, 0x5c, 0x24, 0x08};           /* mov [rsp+8], rbx */
static const uint8_t ORIG_BMS_HEADER[5] = {0xba, 0x16, 0x00, 0x00, 0x00};              /* mov edx, 0x16 */
static const uint8_t ORIG_BMS_BGSWITCH[7] = {0x48, 0x8b, 0x0d, 0x40, 0xf8, 0x95, 0x01}; /* mov rcx,[rip+0x195f840] */

/* Load-Steuerung (jedes Bild waehrend Load): schon hier +0x7c setzen, sonst legt sie die entladene
   Hauptmenue-Buehne neu an (0x876db5). Load-Verlassen PUSHt dann 0x175, fadeIn ueberspringt das Menue. */
/* v27 Fortfahren: statt der Unterszene sofort die Hub-Dateien laden (wie nach der Auswahl); 0x3 bleibt dabei in Load
   (Load-Steuerung aus, Rueckgabe 1), das 0x3-Update startet den Hub, dessen Ende geht nativ ins Hauptmenue. */
int nh_bms_load_ctrl(uint8_t *sm, void *a2, void *a3, void *ret) {
    (void)a2; (void)a3; (void)ret;
    if (g_nh_cont_hub) return 1;
    if (g_nh_stage != NH_BMS || !sm || *(int32_t *)(sm + 0x7c)) return 0;
    *(int32_t *)(sm + 0x7c) = 1; /* direkter Weg in die Unterszene */
    *(int32_t *)(sm + 0x80) = 1; /* 0x175 (nicht Training 0x18b) */
    if (g_nh_continue) {
        nh_pick_hub_demo(g_nh_saved_choice, g_nh_saved_costume);
        if (nh_hub_prepare()) {
            g_nh_cont_hub = 1;
            mlog("Ninja Heroes: Fortfahren - keine Figurenauswahl, Hub mit Figur %d", g_nh_saved_choice);
            return 1;
        }
        g_nh_continue = 0;
        mlog("Ninja Heroes: Fortfahren nicht moeglich - Figurenauswahl");
    }
    mlog("Ninja Heroes: 0x3 Load - Freier-Kampf-Menue wird uebersprungen (ZM %p)", sm);
    return 0;
}

/* v44 "Neues Spiel": bisherige Speicherdatei wird zu ninjaheroes_save_alt.txt (eine Sicherung, ersetzt die vorige),
   danach legt nh_save_choice eine neue an (alle Kinder Level 1); Items/Ryo werden neu geladen (Startpaket). */
static void nh_reset_progress(void) {
    char path[MAX_PATH], alt[MAX_PATH];
    if (!nh_save_path(path)) return;
    strcpy(alt, path);
    char *slash = strrchr(alt, '\\');
    if (!slash) return;
    strcpy(slash + 1, "ninjaheroes_save_alt.txt");
    if (GetFileAttributesA(path) == INVALID_FILE_ATTRIBUTES) {
        mlog("Ninja Heroes: Neues Spiel - keine Speicherdatei vorhanden");
    } else if (MoveFileExA(path, alt, MOVEFILE_REPLACE_EXISTING)) {
        mlog("Ninja Heroes: Neues Spiel - Fortschritt zurueckgesetzt (Sicherung ninjaheroes_save_alt.txt)");
    } else {
        mlog("Ninja Heroes: Neues Spiel - Speicherdatei konnte nicht verschoben werden (%lu)", GetLastError());
        return;
    }
    g_inv_loaded = 0;
    memset(g_inv, 0, sizeof g_inv);
    g_ryo = 0;
    for (int s = 0; s < NG_PAL; s++) g_pal[s] = -1; /* v52 */
    g_nh_saved_choice = 0;
}
static void nh_finish_charsel(int decided) {
    g_nh_charsel_active_diag = 0;
    dump_battle_params("NH_nachAuswahl");
    nh_restore_roster();
    int chosen = nh_prop_remove();
    if (decided && chosen > 0) {
        mlog("Ninja Heroes: Figur bestaetigt, BattleSelectParam+0xF0 = %d", chosen);
        if (g_nh_reset_pending) nh_reset_progress();
        g_nh_reset_pending = 0;
        nh_save_choice(chosen, g_nh_sel_costume);
        nh_pick_hub_demo(chosen, g_nh_sel_costume);
    } else {
        mlog("Ninja Heroes: Auswahl abgebrochen (bestaetigt=%d, Figur=%d) - nichts gespeichert%s", decided, chosen,
             g_nh_reset_pending ? ", Fortschritt bleibt erhalten" : "");
        g_nh_reset_pending = 0;
    }
}

/* Rueckgabe 1 = Rest von Betreten ueberspringen (wie nativ im Durchreich-Fall 0x6d, 0x877db0) */
int nh_bms_onenter(uint8_t *scene, uint8_t *param, void *a3, void *ret) {
    (void)a3; (void)ret;
    int type = -1, prev = -1;
    if (param) { safe_read(param + 8, &type, 4); safe_read(param + 0xc, &prev, 4); }
    if (type == 1) g_nh_cont_hub = 0; /* neue 0x3: Load-Steuerung wieder normal */
    if (g_nh_stage == NH_OFF || g_nh_stage == NH_ARMED) return 0;
    mlog("Ninja Heroes: 0x3 betreten (Auftragstyp %d, vorher 0x%03x %s, Szene %p)", type, prev, scene_name(prev), scene);
    if (g_nh_stage == NH_BMS) {
        g_bms_scene = scene;
        /* Test 30.11.: der Tipps-Ladebildschirm (Typ 1) lag noch ueber der schon laufenden Auswahl (waehlbar, BG zu frueh).
           Das Bild ist nach der Hauptmenue-Abblende ohnehin schwarz -> nur das kleine Lade-Symbol, das 0x3-Load-Verlassen
           nativ beendet; danach blendet 0x149 selbst ein. */
        if (type == 1 && !g_nh_continue) nh_loading_start(LOADING_ICON); /* Fortfahren: Vollbild-Laden im Hub-Start */
        return 0;
    }
    if (g_nh_stage == NH_DEMO && prev == SCENE_DEMO && g_area_next >= 0) {
        /* v49: Tuer betreten - Szene des anderen Gebiets starten (0x3 Update, wie der Hub-Start). Oberflaeche dieses
           Gebiets frei, Musik laeuft weiter, Haus-Bibliothek bleibt (sa70g nutzt sa70z-Texturen). */
        mlog("Ninja Heroes: Tuer - %s -> %s", g_area == AREA_SHOP ? "Bandai-Warenhaus" : "Konoha",
             g_area_next == AREA_SHOP ? "Bandai-Warenhaus" : "Konoha");
        g_area = g_area_next;
        g_area_next = -1;
        g_area_door = 1;
        sh_free(); st_close(); it_free(); ng_free(); nh_fx_free(); hud_free(); np_free(); mm_free();
        nh_demo_prop_remove();
        nh_loading_start(LOADING_ICON);
        g_area_push = 1;
        return 1;
    }
    if (g_nh_stage == NH_DEMO && prev == SCENE_DEMO && g_nb.pending == 1) {
        /* v54: Ninja Battle - Hub-Szene ist zu, das 0x3 Update fordert den Kampf an */
        mlog("Ninja Heroes: Ninja Battle - Hub-Szene zu, Kampf wird vorbereitet");
        nb_free_ui(); sh_free(); st_close(); it_free(); ng_free(); nh_fx_free(); hud_free(); np_free(); mm_free(); /* v55 */
        nh_demo_prop_remove();
        g_nb.pending = 2;
        return 1;
    }
    if (g_nh_stage == NH_BATTLE && prev == SCENE_COMMON_BATTLE) {
        nb_after_battle(param); /* v54: zurueck in den Hub an dieselbe Stelle */
        return 1;
    }
    if (g_nh_stage == NH_DEMO && prev == SCENE_DEMO && g_tf.pending == 1) {
        /* v72: Team-Formation - Hub-Szene ist zu, das 0x3 Update fordert die Auswahl an */
        mlog("Ninja Heroes: %s - Hub-Szene zu, wird vorbereitet", g_tf.kind == 1 ? "Online Profil" : "Team-Formation");
        nb_free_ui(); sh_free(); st_close(); it_free(); ng_free(); nh_fx_free(); hud_free(); np_free(); mm_free();
        nh_demo_prop_remove();
        g_tf.pending = 2;
        return 1;
    }
    if (g_nh_stage == NH_TEAM && prev == SCENE_FB_CHARSEL) {
        tf_after(param); /* v72 */
        return 1;
    }
    if (g_nh_stage == NH_TEAM && prev == SCENE_NETCARD_MENU) {
        op_after(); /* v75 */
        return 1;
    }
    if (g_nh_stage == NH_DEMO && prev == SCENE_DEMO) {
        /* Hub-Szene kam unerwartet zurueck: nie das Freier-Kampf-Menue zeigen, nativ ins Hauptmenue */
        mlog("Ninja Heroes: Hub-Szene beendet (0x14a schliesst sich bei End selbst) - zurueck ins Hauptmenue");
        g_demo_end_sent = 1;
        nh_demo_prop_remove();
        void *m = *(void **)(g_base + RVA_SCENE_MGR_PTR);
        nh_set_stage(NH_OFF);
        g_bms_scene = NULL;
        if (m && ((int (*)(void *, int))(g_base + RVA_SCENE_IN_STACK))(m, SCENE_GAME_MODE_SELECT)) {
            ((void (*)(void *, int))(g_base + RVA_SCENE_BACK))(m, SCENE_GAME_MODE_SELECT);
            return 1;
        }
        return 0;
    }
    if (prev != NH_SCENE_CHARSEL) return 0; /* NH_CHARSEL, aber nicht von 0x149 -> nicht eingreifen */
    int decided = 0;
    if (type == 2) safe_read(param + 0x18, &decided, 4); /* Pop-Parameter von 0x149: 1 Bestaetigt, 0 Abbruch */
    nh_finish_charsel(decided);
    void *mgr = *(void **)(g_base + RVA_SCENE_MGR_PTR);
    if (decided && nh_hub_prepare()) return 1; /* Hub: Dateien laden (0x3-Update wartet), dann Szene */
    if (mgr && ((int (*)(void *, int))(g_base + RVA_SCENE_IN_STACK))(mgr, SCENE_GAME_MODE_SELECT)) {
        ((void (*)(void *, int))(g_base + RVA_SCENE_BACK))(mgr, SCENE_GAME_MODE_SELECT);
        nh_set_stage(NH_OFF);
        g_bms_scene = NULL;
        mlog("Ninja Heroes: zurueck ins Hauptmenue (POP BIS 0x007), Freier-Kampf-Menue nicht geoeffnet");
        return 1;
    }
    mlog("Ninja Heroes: Hauptmenue nicht im Stapel - Rueckfall: Freier-Kampf-Menue");
    nh_set_stage(NH_OFF);
    g_bms_scene = NULL;
    return 0;
}

/* ---- Speicher in Reichweite der EXE (+-2 GB, fuer rel32/disp32) ---- */
static uint8_t *alloc_near_image(size_t size) {
    IMAGE_NT_HEADERS *nt = (IMAGE_NT_HEADERS *)(g_base + ((IMAGE_DOS_HEADER *)g_base)->e_lfanew);
    uintptr_t start = ((uintptr_t)g_base + nt->OptionalHeader.SizeOfImage + 0xFFFF) & ~(uintptr_t)0xFFFF;
    for (uintptr_t a = start; a < (uintptr_t)g_base + 0x70000000u; a += 0x10000) {
        void *p = VirtualAlloc((void *)a, size, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE);
        if (p) return (uint8_t *)p;
    }
    return NULL;
}

static int check_exe(void) {
    const uint32_t *st = (const uint32_t *)(g_base + RVA_STAGE_TABLE);
    for (int i = 0; i < 5; i++) {
        if (st[i] != STAGE_HASHES[i]) { mlog("FEHLER: Stage-Tabelle [%d] = %08x", i, st[i]); return 0; }
    }
    if (st[5] != 0 && st[5] != STAGE_HASH_ADV) { mlog("FEHLER: Luecke hinter Stage-Tabelle belegt"); return 0; }
    int cnt = *(int *)(g_base + RVA_MODE_COUNT);
    if (cnt != 5 && cnt != MODE_COUNT_NEW) { mlog("FEHLER: Modus-Anzahl = %d", cnt); return 0; }
    if (strcmp((const char *)g_base + RVA_ANIM_TABLE, "modesel_his01_ent") != 0 ||
        strcmp((const char *)g_base + RVA_ANIM_TABLE + 4 * 0x200 + 3 * 0x80, "modesel_col01_out") != 0) {
        mlog("FEHLER: Animations-Tabelle passt nicht");
        return 0;
    }
    for (int i = 0; i < 6; i++) {
        const uint8_t *s = g_base + ANIM_LEA_SITES[i];
        uint32_t disp;
        memcpy(&disp, s + 3, 4);
        if (s[0] != 0x49 || s[1] != 0x8d || s[2] != 0x9f || disp < RVA_ANIM_TABLE ||
            disp >= RVA_ANIM_TABLE + 0x200) {
            mlog("FEHLER: lea-Stelle %x passt nicht", ANIM_LEA_SITES[i]);
            return 0;
        }
    }
    if (memcmp(g_base + RVA_FLASH_CALLBACK, ORIG_FLASH_CALLBACK, sizeof ORIG_FLASH_CALLBACK) != 0) {
        mlog("FEHLER: Flash-Rueckruf passt nicht");
        return 0;
    }
    return 1;
}

static void write_code(uint8_t *dst, const void *src, size_t n) {
    DWORD old;
    VirtualProtect(dst, n, PAGE_EXECUTE_READWRITE, &old);
    memcpy(dst, src, n);
    VirtualProtect(dst, n, old, &old);
    FlushInstructionCache(GetCurrentProcess(), dst, n);
}

/* Vorschalt-Haken: vor der Funktion handler(rcx, rdx, r8, Ruecksprungadresse) aufrufen, dann normal weiter.
   Die ersten len Bytes (>= 5, ohne Adressbezug) laufen im Sprungbrett. Register rcx/rdx/r8/r9 bleiben erhalten. */
static uint8_t *g_tramp;
static size_t g_tramp_used;
enum { HOOK_PLAIN = 0, HOOK_REWRITE_EDX = 1, HOOK_SKIP = 2, HOOK_RET = 3 };
static int hook_prefix_ex(uintptr_t rva, const uint8_t *orig, size_t len, void *handler, int mode,
                          const char *name);
static int hook_prefix(uintptr_t rva, const uint8_t *orig, size_t len, void *handler, const char *name) {
    return hook_prefix_ex(rva, orig, len, handler, HOOK_PLAIN, name);
}
/* mode HOOK_REWRITE_EDX: Rueckgabewert (int) des Handlers ersetzt das 2. Argument (edx) fuer die Original-Funktion.
   mode HOOK_SKIP: Rueckgabewert != 0 -> Original-Funktion wird nicht ausgefuehrt (sofort ret, nur fuer void).
   mode HOOK_RET (v44): Zeiger-Rueckgabe des Handlers != NULL -> sofort ret mit diesem Wert (rax, alle 64 Bit
   geprueft), NULL -> Original-Funktion laeuft normal. */
static int hook_prefix_ex(uintptr_t rva, const uint8_t *orig, size_t len, void *handler, int mode,
                          const char *name) {
    uint8_t *site = g_base + rva;
    if (len < 5 || memcmp(site, orig, len) != 0) {
        mlog("FEHLER: %s passt nicht zur EXE-Version, nicht gepatcht", name);
        return 0;
    }
    uint8_t *tr = g_tramp + g_tramp_used, *p = tr, *site_next = site + len;
    *p++ = 0x51; *p++ = 0x52; *p++ = 0x41; *p++ = 0x50; *p++ = 0x41; *p++ = 0x51; /* push rcx, rdx, r8, r9 */
    *p++ = 0x4c; *p++ = 0x8b; *p++ = 0x4c; *p++ = 0x24; *p++ = 0x20;             /* mov r9, [rsp+0x20] (Ruecksprung) */
    *p++ = 0x48; *p++ = 0x83; *p++ = 0xec; *p++ = 0x28;                         /* sub rsp, 0x28 */
    *p++ = 0x48; *p++ = 0xb8; memcpy(p, &handler, 8); p += 8;                   /* mov rax, handler */
    *p++ = 0xff; *p++ = 0xd0;                                                   /* call rax */
    if (mode == HOOK_REWRITE_EDX) {
        *p++ = 0x89; *p++ = 0x44; *p++ = 0x24; *p++ = 0x38;                     /* mov [rsp+0x38], eax (gesich. rdx) */
    }
    *p++ = 0x48; *p++ = 0x83; *p++ = 0xc4; *p++ = 0x28;                         /* add rsp, 0x28 */
    *p++ = 0x41; *p++ = 0x59; *p++ = 0x41; *p++ = 0x58; *p++ = 0x5a; *p++ = 0x59; /* pop r9, r8, rdx, rcx */
    if (mode == HOOK_SKIP) {
        *p++ = 0x85; *p++ = 0xc0;                                               /* test eax, eax */
        *p++ = 0x74; *p++ = 0x01;                                               /* jz +1 (weiter mit Original) */
        *p++ = 0xc3;                                                            /* ret (Original uebersprungen) */
    }
    if (mode == HOOK_RET) {
        *p++ = 0x48; *p++ = 0x85; *p++ = 0xc0;                                  /* test rax, rax */
        *p++ = 0x74; *p++ = 0x01;                                               /* jz +1 (weiter mit Original) */
        *p++ = 0xc3;                                                            /* ret rax (eigener Wert) */
    }
    memcpy(p, site, len); p += len;                                             /* Original-Befehle */
    *p++ = 0xff; *p++ = 0x25; memset(p, 0, 4); p += 4;                          /* jmp [rip+0] */
    memcpy(p, &site_next, 8); p += 8;
    g_tramp_used += ((size_t)(p - tr) + 15) & ~(size_t)15;

    uint8_t jmp[16];
    int32_t rel = (int32_t)((intptr_t)tr - (intptr_t)(site + 5));
    jmp[0] = 0xe9;
    memcpy(jmp + 1, &rel, 4);
    for (size_t i = 5; i < len; i++) jmp[i] = 0x90;
    write_code(site, jmp, len);
    mlog("%s gepatcht", name);
    return 1;
}

/* Spielfehler (auch ohne Mod, Absturz 27.11.): Zufallsauswahl zu Kampfbeginn (Funktion 0x945760, Liste mit
   Freischalt-Pruefung, vermutlich Anime-Song-BGM) rechnet rand() % Anzahl auch bei Anzahl 0 -> Division durch 0.
   Absicherung bei 0x9458ba (cmp ebx,1 / jle 0x945925): 0 Eintraege -> 0x945988 ("nichts gefunden", ebp = -1). */
#define RVA_BGM_RAND_CMP  0x9458ba
#define RVA_BGM_RAND_MANY 0x9458bf /* > 1 Eintrag: normaler Weg */
#define RVA_BGM_RAND_ONE  0x945925 /* 1 Eintrag: normaler Weg */
#define RVA_BGM_RAND_NONE 0x945988 /* nichts gefunden */
static const uint8_t ORIG_BGM_RAND[5] = {0x83, 0xfb, 0x01, 0x7e, 0x66}; /* cmp ebx,1 ; jle +0x66 */

/* v40-v52: ScriptLoadXfbin/ScriptUnloadXfbin ohne Hauptmenue-Verwalter [0x21d7608] ganz ueberspringen (Absturz
   0x79959e, Test v39). Ab v53 nur noch Rueckfall, falls patch_xfbin_hub nicht passt (siehe "v53: Symbol-Lader"). */
static int nh_xfbin_owner_guard(void) {
    if (*(void **)(g_base + RVA_XFBIN_OWNER)) return 0;
    static int logged;
    if (!logged++) mlog("Items: Script(Un)LoadXfbin ohne Verwalter [0x21d7608] - uebersprungen");
    return 1;
}

static void put_jmp_abs(uint8_t *p, void *target) {
    p[0] = 0xff; p[1] = 0x25; memset(p + 2, 0, 4); memcpy(p + 6, &target, 8); /* jmp [rip+0] */
}

static void fix_bgm_random_div0(void) {
    uint8_t *site = g_base + RVA_BGM_RAND_CMP;
    if (memcmp(site, ORIG_BGM_RAND, sizeof ORIG_BGM_RAND) != 0 ||
        g_base[RVA_BGM_RAND_MANY - 0] != 0x41 /* mov ecx,[r14+..] */) {
        mlog("FEHLER: Absicherung Zufallsauswahl passt nicht zur EXE-Version, nicht gepatcht");
        return;
    }
    uint8_t *t = g_tramp + g_tramp_used, *p = t;
    *p++ = 0x83; *p++ = 0xfb; *p++ = 0x01;   /* 0:  cmp ebx, 1           */
    *p++ = 0x7f; *p++ = 0x12;                /* 3:  jg  +0x12 -> 23 (viele) */
    *p++ = 0x85; *p++ = 0xdb;                /* 5:  test ebx, ebx        */
    *p++ = 0x74; *p++ = 0x1c;                /* 7:  je  +0x1c -> 37 (keiner) */
    put_jmp_abs(p, g_base + RVA_BGM_RAND_ONE);  p += 14; /* 9:  genau 1  */
    put_jmp_abs(p, g_base + RVA_BGM_RAND_MANY); p += 14; /* 23: viele    */
    put_jmp_abs(p, g_base + RVA_BGM_RAND_NONE); p += 14; /* 37: keiner   */
    g_tramp_used += ((size_t)(p - t) + 15) & ~(size_t)15;
    uint8_t jmp[5] = {0xe9};
    int32_t rel = (int32_t)((intptr_t)t - (intptr_t)(site + 5));
    memcpy(jmp + 1, &rel, 4);
    write_code(site, jmp, 5);
    mlog("Absicherung Zufallsauswahl (Division durch 0 bei 0 Eintraegen) gepatcht");
}

/* 0x3 Betreten stellt den Hauptmenue-Hintergrund auf Freier Kampf (Modus 2: [bg+0x158] = 2 und Naruto/Buehne
   umschalten, 0x877dc1..0x877e2c). Im Ninja-Heroes-Ablauf bleibt der Abenteuer-Hintergrund (5) stehen:
   0x877dc1 (mov rcx,[0x21d7608], 7 Byte) -> Sprungbrett: g_nh_keep_bg ? weiter bei 0x877e31 : Original.
   rax ist an beiden Zielen tot (0x877de2 call, 0x877e31 mov rax,[rbx+0x128]). */
static int patch_bms_keep_bg(void) {
    uint8_t *site = g_base + RVA_BMS_BGSWITCH;
    if (memcmp(site, ORIG_BMS_BGSWITCH, sizeof ORIG_BMS_BGSWITCH) != 0 ||
        memcmp(g_base + RVA_BMS_BGSWITCH_CONT, "\x83\xb9\x58\x01\x00\x00\x02", 7) != 0 ||
        memcmp(g_base + RVA_BMS_BGSWITCH_SKIP, "\x48\x8b\x83\x28\x01\x00\x00", 7) != 0) {
        mlog("FEHLER: 0x3-Hintergrund-Stelle passt nicht zur EXE-Version, nicht gepatcht");
        return 0;
    }
    uint8_t *t = g_tramp + g_tramp_used, *p = t;
    const void *flag = (const void *)&g_nh_keep_bg;
    uint8_t *bgptr = g_base + RVA_BG_MGR_PTR;
    *p++ = 0x48; *p++ = 0xb8; memcpy(p, &flag, 8); p += 8;   /* mov rax, &g_nh_keep_bg */
    *p++ = 0x83; *p++ = 0x38; *p++ = 0x00;                   /* cmp dword [rax], 0 */
    *p++ = 0x75; *p++ = 0x1b;                                /* jne +0x1b -> skip */
    *p++ = 0x48; *p++ = 0xb9; memcpy(p, &bgptr, 8); p += 8;  /* mov rcx, &[0x21d7608] */
    *p++ = 0x48; *p++ = 0x8b; *p++ = 0x09;                   /* mov rcx, [rcx] (= Original-Befehl) */
    put_jmp_abs(p, g_base + RVA_BMS_BGSWITCH_CONT); p += 14; /* weiter wie Original */
    put_jmp_abs(p, g_base + RVA_BMS_BGSWITCH_SKIP); p += 14; /* skip: Hintergrund nicht umstellen */
    g_tramp_used += ((size_t)(p - t) + 15) & ~(size_t)15;
    uint8_t jmp[7] = {0xe9, 0, 0, 0, 0, 0x90, 0x90};
    int32_t rel = (int32_t)((intptr_t)t - (intptr_t)(site + 5));
    memcpy(jmp + 1, &rel, 4);
    write_code(site, jmp, sizeof jmp);
    mlog("0x3-Hintergrund (Ninja Heroes behaelt Abenteuer-Hintergrund) gepatcht");
    return 1;
}

/* 0x3-fadeIn legt den Kopf "Freier Kampf" an (verdeckt in der Auswahl die oberen Figuren). Im Ninja-Heroes-Ablauf
   wie nativ in den Netzwerk-Lobbys ueberspringen: 0x877024 -> g_nh_keep_bg ? 0x8771c4 : Original.
   rax ist an beiden Zielen tot (0x877030 call, 0x8771c4 mov rax,[rdi]). */
/* v72e: Roster-Suche nach Code (0x529440, 66 Aufrufer) in C nachgebaut. Test v72d: Absturz exe+75341f - die
   ausgeblendete Seite 2 hat Figur 0 (Teams werden beim 0x176-Betreten geleert), deren Code fehlt im gefilterten Roster
   der Erwachten -> NULL -> [NULL+0x18]. Waehrend der Team-Formation liefert die Suche dann den ersten Eintrag. */
#define RVA_ROSTER_FIND 0x529440
static const uint8_t ORIG_ROSTER_FIND[15] = {0x48, 0x89, 0x5c, 0x24, 0x08, 0x48, 0x89, 0x7c, 0x24, 0x10,
                                             0x48, 0x8b, 0xfa, 0x33, 0xdb};
static int g_tf_find_miss;
static uint8_t *nh_roster_find(uint8_t *mgr, const char *code) {
    if (!code) return NULL;
    uint8_t **b = *(uint8_t ***)(mgr + 0x30), **e = *(uint8_t ***)(mgr + 0x38), *hit = NULL;
    for (uint8_t **q = b; q != e; q++) {
        uint8_t *ent = *q;
        if (ent && *(const char **)ent && !strcmp(*(const char **)ent, code)) hit = ent; /* wie Original: letzter Treffer */
    }
    if (!hit && g_nh_stage == NH_TEAM && g_roster_swapped && b != e) {
        hit = *b;
        if (g_tf_find_miss++ < 5) mlog("Team-Formation: Roster ohne '%s' - erster Eintrag statt dessen", code);
    }
    return hit;
}
static int patch_roster_find(void) {
    uint8_t *site = g_base + RVA_ROSTER_FIND;
    if (memcmp(site, ORIG_ROSTER_FIND, sizeof ORIG_ROSTER_FIND) != 0) {
        mlog("FEHLER: Roster-Suche passt nicht zur EXE-Version, nicht gepatcht");
        return 0;
    }
    uint8_t jmp[14];
    put_jmp_abs(jmp, (void *)nh_roster_find);
    write_code(site, jmp, sizeof jmp);
    mlog("Roster-Suche (Team-Formation-Ersatz) gepatcht");
    return 1;
}
static int patch_bms_no_header(void) {
    uint8_t *site = g_base + RVA_BMS_HEADER;
    if (memcmp(site, ORIG_BMS_HEADER, sizeof ORIG_BMS_HEADER) != 0 ||
        memcmp(g_base + RVA_BMS_HEADER_CONT, "\x48\x8b\x0d", 3) != 0 ||
        memcmp(g_base + RVA_BMS_HEADER_SKIP, "\x48\x8b\x07", 3) != 0) {
        mlog("FEHLER: 0x3-Kopf-Stelle passt nicht zur EXE-Version, nicht gepatcht");
        return 0;
    }
    uint8_t *t = g_tramp + g_tramp_used, *p = t;
    const void *flag = (const void *)&g_nh_keep_bg;
    *p++ = 0x48; *p++ = 0xb8; memcpy(p, &flag, 8); p += 8;    /* mov rax, &g_nh_keep_bg */
    *p++ = 0x83; *p++ = 0x38; *p++ = 0x00;                    /* cmp dword [rax], 0 */
    *p++ = 0x75; *p++ = 0x13;                                 /* jne +0x13 -> skip */
    *p++ = 0xba; *p++ = 0x16; *p++ = 0; *p++ = 0; *p++ = 0;   /* mov edx, 0x16 (Original) */
    put_jmp_abs(p, g_base + RVA_BMS_HEADER_CONT); p += 14;    /* weiter wie Original */
    put_jmp_abs(p, g_base + RVA_BMS_HEADER_SKIP); p += 14;    /* skip: kein Kopf */
    g_tramp_used += ((size_t)(p - t) + 15) & ~(size_t)15;
    uint8_t jmp[5] = {0xe9};
    int32_t rel = (int32_t)((intptr_t)t - (intptr_t)(site + 5));
    memcpy(jmp + 1, &rel, 4);
    write_code(site, jmp, sizeof jmp);
    mlog("0x3-Kopf (im Ninja-Heroes-Ablauf ausgeblendet) gepatcht");
    return 1;
}

static void apply_patches(void) {
    if (!check_exe()) {
        mlog("EXE-Version passt nicht - nichts gepatcht");
        return;
    }
    uint8_t *mem = alloc_near_image(0x10000);
    if (!mem) {
        mlog("FEHLER: kein Speicher in Reichweite der EXE - nichts gepatcht");
        return;
    }

    /* 1. Animationsnamen: 5 Original-Modi kopieren + Modus 5 */
    uint8_t *names = mem;
    memcpy(names, g_base + RVA_ANIM_TABLE, 5 * 0x200);
    memset(names + 5 * 0x200, 0, 0x200);
    for (int ph = 0; ph < 4; ph++) strcpy((char *)names + NH_BG_MODE * 0x200 + ph * 0x80, NH_ANIMS[ph]);
    uint32_t names_rva = (uint32_t)(names - g_base);

    g_tramp = mem + 0x1000;

    /* ---- ab hier wird die EXE veraendert ---- */
    for (int i = 0; i < 6; i++) {
        uint8_t *s = g_base + ANIM_LEA_SITES[i];
        uint32_t disp;
        memcpy(&disp, s + 3, 4);
        disp = names_rva + (disp - RVA_ANIM_TABLE);
        write_code(s + 3, &disp, 4);
    }
    mlog("Animations-Tabelle: 6 Modi bei RVA %x", names_rva);

    uint32_t *st = (uint32_t *)(g_base + RVA_STAGE_TABLE);
    st[NH_BG_MODE] = STAGE_HASH_ADV;
    *(int *)(g_base + RVA_MODE_COUNT) = MODE_COUNT_NEW;
    mlog("Stage-Tabelle: Modus %d = STAGE_MODESEL_ADV, Anzahl %d", NH_BG_MODE, MODE_COUNT_NEW);

    fix_bgm_random_div0();
    {
        static const uint8_t O_XF[5] = {0x48, 0x89, 0x5c, 0x24, 0x10};
        int xf = patch_xfbin_hub(); /* v53: Symbole im Hub; sonst wie v40-v52 ganz ueberspringen */
        hook_prefix_ex(0x780720, O_XF, 5, (void *)(xf ? nh_xfbin_load_guard : nh_xfbin_owner_guard), HOOK_SKIP,
                       "ScriptLoadXfbin-Absicherung");
        hook_prefix_ex(0x780950, O_XF, 5, (void *)(xf ? nh_xfbin_unload_guard : nh_xfbin_owner_guard), HOOK_SKIP,
                       "ScriptUnloadXfbin-Absicherung");
    }
    hook_prefix(RVA_FLASH_CALLBACK, ORIG_FLASH_CALLBACK, sizeof ORIG_FLASH_CALLBACK, (void *)nh_flash_callback,
                "Flash-Rueckruf (Ninja Heroes 20 -> Hintergrund 5, Protokoll)");
    hook_prefix(RVA_SCENE_PUSH, ORIG_SCENE_5, sizeof ORIG_SCENE_5, (void *)nh_scene_push, "Szenen-Ersetzen-Protokoll");
    hook_prefix(RVA_SCENE_BACK, ORIG_SCENE_BACK, sizeof ORIG_SCENE_BACK, (void *)nh_scene_back, "Szenen-Pop-Protokoll");
    if (!memcmp(g_base + RVA_ST_ISOPENMEM, ORIG_ST_ISOPENMEM, 7)) {
        static const uint8_t mem_on[7] = {0xb2, 0x01, 0x90, 0x90, 0x90, 0x90, 0x90}; /* mov dl, 1 */
        write_code(g_base + RVA_ST_ISOPENMEM, mem_on, 7);
        g_st_mem_patched = 1;
        mlog("v75b Startmenue: Punkt Online Profil (IsOpenMemory) gepatcht");
    } else mlog("FEHLER: v75b IsOpenMemory passt nicht zur EXE-Version");
    hook_prefix_ex(RVA_COLL_OWNED, ORIG_COLL_OWNED, sizeof ORIG_COLL_OWNED, (void *)nh_coll_owned, HOOK_RET,
                   "v75 Titel frei (Sammlungs-Besitz Art 1)");
    patch_card_rec(); /* v80 */
    hook_prefix_ex(RVA_ACC_ATTACH, ORIG_ACC_ATTACH, sizeof ORIG_ACC_ATTACH, (void *)nh_acc_attach, HOOK_PLAIN,
                   "v80 Anpassungen im Ninja Battle");
    hook_prefix_ex(RVA_ACC_CLEAR, ORIG_ACC_CLEAR, sizeof ORIG_ACC_CLEAR, (void *)nh_acc_clear, HOOK_SKIP,
                   "v86 Hub-Zubehoer vor fremdem ClearAccesory schuetzen");
    /* Ninja-Heroes-Ablauf nur, wenn alle drei 0x3-Stellen passen; sonst bleibt OK auf Ninja Heroes = Freier Kampf */
    if (memcmp(g_base + RVA_BMS_ONENTER, ORIG_BMS_ONENTER, sizeof ORIG_BMS_ONENTER) == 0 &&
        memcmp(g_base + RVA_BMS_LOAD_CTRL, ORIG_BMS_LOAD_CTRL, sizeof ORIG_BMS_LOAD_CTRL) == 0 &&
        patch_bms_keep_bg() && patch_bms_no_header()) {
        patch_roster_find(); /* v72e: eigenstaendig, Fehler stoppt die anderen Haken nicht */
        patch_font_rm();     /* v72h */
        hook_prefix_ex(RVA_BMS_ONENTER, ORIG_BMS_ONENTER, sizeof ORIG_BMS_ONENTER, (void *)nh_bms_onenter, HOOK_SKIP,
                       "0x3 Betreten (Ninja-Heroes-Rueckkehr)");
        {   /* v72f: 0x176 Select-Update (Team-Formation: Seite 2 aus) */
            static const uint8_t ORIG_TF_SELECT[6] = {0x40, 0x57, 0x48, 0x83, 0xec, 0x40};
            hook_prefix_ex(0x88c5c0, ORIG_TF_SELECT, sizeof ORIG_TF_SELECT, (void *)nh_tf_select, HOOK_SKIP,
                           "0x176 Auswahl (Team-Formation 1 Seite)");
        }
        hook_prefix_ex(RVA_BMS_LOAD_CTRL, ORIG_BMS_LOAD_CTRL, sizeof ORIG_BMS_LOAD_CTRL, (void *)nh_bms_load_ctrl,
                       HOOK_SKIP, "0x3 Load-Steuerung (Menue ueberspringen / Fortfahren)");
        hook_prefix_ex(RVA_MENU_DECIDE, ORIG_MENU_DECIDE, sizeof ORIG_MENU_DECIDE, (void *)nh_menu_decide, HOOK_SKIP,
                       "Hauptmenue Decide (Abfrage Fortfahren/Neu anfangen)");
        nh_msg_init(); /* v44: eigene Texte nur in Ninja-Heroes-Fenstern */
        hook_prefix_ex(RVA_MSG_BY_KEY, ORIG_MSG_BY_KEY, sizeof ORIG_MSG_BY_KEY, (void *)nh_msg_by_key, HOOK_RET,
                       "Texte per Schluessel (Ninja-Heroes-Menues)");
        hook_prefix_ex(RVA_MSG_BY_CRC, ORIG_MSG_BY_CRC, sizeof ORIG_MSG_BY_CRC, (void *)nh_msg_by_crc, HOOK_RET,
                       "Texte per CRC (Ninja-Heroes-Menues)");
        if (dt_site_ok(RVA_DT_RET_TITLE) && dt_site_ok(RVA_DT_RET_RANK) && dt_site_ok(RVA_DT_RET_HIDEBONUS) &&
            dt_site_ok(RVA_DT_RET_COND) && dt_site_ok(RVA_DT_RET_BCOND) && dt_site_ok(RVA_LOOT_RET_EFF) &&
            dt_site_ok(RVA_PAL_RET_NUM1) && dt_site_ok(RVA_PAL_RET_NUM2))
            g_dt_hooked = hook_prefix_ex(RVA_UI_INVOKE, ORIG_UI_INVOKE, sizeof ORIG_UI_INVOKE, (void *)nh_ui_invoke,
                                         HOOK_SKIP, "AS-Aufruf (v60 Kampfvorgaben: Spieler, Bonus, Online-Rang)");
        else mlog("FEHLER: Kampfvorgaben-Aufrufstellen passen nicht zur EXE-Version, nicht gepatcht");
        if (!memcmp(g_base + RVA_ITEM_GAUGE_ZERO, ORIG_GAUGE_ZERO, sizeof ORIG_GAUGE_ZERO) &&
            !memcmp(g_base + RVA_ITEM_GAUGE_FULL, ORIG_GAUGE_FULL, sizeof ORIG_GAUGE_FULL) &&
            !memcmp(g_base + RVA_ITEM_GAUGE_ADD, ORIG_GAUGE_ADD, sizeof ORIG_GAUGE_ADD)) { /* v62: alle drei oder keiner */
            hook_prefix_ex(RVA_ITEM_GAUGE_ZERO, ORIG_GAUGE_ZERO, sizeof ORIG_GAUGE_ZERO, (void *)nh_item_gauge_zero,
                           HOOK_SKIP, "Werkzeug benutzt (v62 Verbrauch zaehlen)");
            hook_prefix_ex(RVA_ITEM_GAUGE_FULL, ORIG_GAUGE_FULL, sizeof ORIG_GAUGE_FULL, (void *)nh_item_gauge_full,
                           HOOK_SKIP, "Werkzeug-Leiste voll (v62 Sperre)");
            hook_prefix_ex(RVA_ITEM_GAUGE_ADD, ORIG_GAUGE_ADD, sizeof ORIG_GAUGE_ADD, (void *)nh_item_gauge_add,
                           HOOK_SKIP, "Werkzeug-Leiste laden (v62 Sperre)");
            g_nbi_hooked = 1;
        } else mlog("FEHLER: Werkzeug-Leisten passen nicht zur EXE-Version - Ninja Battles mit Standard-Set");
        if (!memcmp(g_base + RVA_GAUGE_UPDATE, ORIG_GAUGE_UPDATE, sizeof ORIG_GAUGE_UPDATE) &&
            !memcmp(g_base + RVA_DUEL_HUD_SHOW, ORIG_HUD_SHOWHIDE, sizeof ORIG_HUD_SHOWHIDE) &&
            !memcmp(g_base + RVA_DUEL_HUD_HIDE, ORIG_HUD_SHOWHIDE, sizeof ORIG_HUD_SHOWHIDE)) { /* v64: alle drei oder keiner */
            hook_prefix(RVA_GAUGE_UPDATE, ORIG_GAUGE_UPDATE, sizeof ORIG_GAUGE_UPDATE, (void *)nh_gauge_update,
                        "Kampf-Leisten-Update (v64 Kampf-Anzeige Name/Rang/KP)");
            hook_prefix(RVA_DUEL_HUD_SHOW, ORIG_HUD_SHOWHIDE, sizeof ORIG_HUD_SHOWHIDE, (void *)nh_duel_hud_show,
                        "Kampf-Anzeige einblenden (v64)");
            hook_prefix(RVA_DUEL_HUD_HIDE, ORIG_HUD_SHOWHIDE, sizeof ORIG_HUD_SHOWHIDE, (void *)nh_duel_hud_hide,
                        "Kampf-Anzeige ausblenden (v64)");
            g_bh_hooked = 1;
        } else mlog("FEHLER: Kampf-Anzeige-Stellen passen nicht zur EXE-Version - ohne Namen/Rang/KP im Kampf");
        hook_prefix_ex(RVA_SCENE_CHANGE, ORIG_SCENE_5, sizeof ORIG_SCENE_5, (void *)nh_scene_change, HOOK_REWRITE_EDX,
                       "Szenen-PUSH (Protokoll + Ninja-Heroes-Unterszene)");
        hook_prefix(RVA_DEMO_UPDATE, ORIG_DEMO_UPDATE, sizeof ORIG_DEMO_UPDATE, (void *)nh_demo_update,
                    "0x14a Update (Hub-Szene beenden)");
        hook_prefix(RVA_BMS_UPDATE, ORIG_BMS_UPDATE, sizeof ORIG_BMS_UPDATE, (void *)nh_bms_update,
                    "0x3 Update (Hub-Dateien abwarten)");
        static const uint8_t O_POP[8] = {0x40, 0x53, 0x56, 0x57, 0x48, 0x83, 0xec, 0x30};
        static const uint8_t O_M10[5] = {0x48, 0x89, 0x5c, 0x24, 0x10};
        static const uint8_t O_M18[5] = {0x48, 0x89, 0x5c, 0x24, 0x18};
        static const uint8_t O_M08[5] = {0x48, 0x89, 0x5c, 0x24, 0x08};
        hook_prefix(0x109e330, O_POP, 8, (void *)nh_diag_pop, "Diagnose: Szenen-POP");
        hook_prefix(0x678b10, O_M10, 5, (void *)nh_diag_charsel_pop, "Diagnose: 0x149-POP");
        hook_prefix(0x87fa40, O_M18, 5, (void *)nh_diag_demo_load, "Diagnose: 0x14a Load");
        hook_prefix(0x1dab90, O_M08, 5, (void *)nh_diag_stage_load, "Diagnose: 0x153 Update");
        hook_prefix(0xa80df0, O_M08, 5, (void *)nh_diag_house, "Diagnose: Platzhalter-Haus");
        g_nb_fin_hooked = hook_prefix(RVA_BMS_STATE_FINALIZE, O_M10, 5, (void *)nh_bms_finalize,
                                      "0x3-Abbau (v55: Survival-Verwalter vorher zurueck)");
    } else {
        mlog("FEHLER: 0x3-Stellen passen nicht - Ninja-Heroes-Auswahl deaktiviert");
        hook_prefix(RVA_SCENE_CHANGE, ORIG_SCENE_5, sizeof ORIG_SCENE_5, (void *)nh_scene_push_log, "Szenen-PUSH-Protokoll");
    }
    install_diag();
}

/* v72b: Absturz-Protokoll (Test v72 "crash", kein Windows-Abbild mehr - Grenze 10 erreicht). Nur Zugriffsfehler,
   hoechstens 3x protokollieren; danach normal weiter (EXCEPTION_CONTINUE_SEARCH). Ruecksprung-Kandidaten = Werte auf dem
   Stapel, die in den EXE-Code zeigen. */
static volatile LONG g_crash_n;
static LONG CALLBACK nh_crash_veh(EXCEPTION_POINTERS *ep) {
    if (!ep || !ep->ExceptionRecord || ep->ExceptionRecord->ExceptionCode != EXCEPTION_ACCESS_VIOLATION) return EXCEPTION_CONTINUE_SEARCH;
    if (InterlockedIncrement(&g_crash_n) > 3) return EXCEPTION_CONTINUE_SEARCH;
    CONTEXT *c = ep->ContextRecord;
    IMAGE_NT_HEADERS *nt = (IMAGE_NT_HEADERS *)(g_base + ((IMAGE_DOS_HEADER *)g_base)->e_lfanew);
    uintptr_t lo = (uintptr_t)g_base + 0x1000, hi = (uintptr_t)g_base + nt->OptionalHeader.SizeOfImage;
    uintptr_t rip = (uintptr_t)c->Rip;
    ULONG_PTR *info = ep->ExceptionRecord->ExceptionInformation;
    mlog("ABSTURZ: Zugriffsfehler bei %s+%llx (%s %p), Szenen-Zustand %d", rip >= lo && rip < hi ? "exe" : "?",
         (unsigned long long)(rip >= lo && rip < hi ? rip - (uintptr_t)g_base : rip), info[0] ? "schreiben" : "lesen",
         (void *)info[1], g_nh_stage);
    mlog("  rax %llx rbx %llx rcx %llx rdx %llx rsi %llx rdi %llx", c->Rax, c->Rbx, c->Rcx, c->Rdx, c->Rsi, c->Rdi);
    mlog("  r8 %llx r9 %llx r10 %llx r11 %llx r12 %llx r13 %llx r14 %llx r15 %llx rsp %llx", c->R8, c->R9, c->R10, c->R11,
         c->R12, c->R13, c->R14, c->R15, c->Rsp);
    char b[512] = "";
    uintptr_t *sp = (uintptr_t *)c->Rsp;
    int n = 0;
    for (int k = 0; k < 600 && n < 24; k++) {
        uintptr_t v;
        if (!safe_read(sp + k, &v, 8)) break;
        if (v >= lo && v < hi) {
            size_t l = strlen(b);
            snprintf(b + l, sizeof b - l, " %llx", (unsigned long long)(v - (uintptr_t)g_base));
            n++;
        }
    }
    mlog("  Stapel (EXE):%s", b);
    return EXCEPTION_CONTINUE_SEARCH;
}
BOOL WINAPI DllMain(HINSTANCE inst, DWORD reason, LPVOID reserved) {
    (void)reserved;
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(inst);
        g_base = (uint8_t *)GetModuleHandleW(NULL);
        char path[MAX_PATH];
        GetModuleFileNameA(NULL, path, MAX_PATH);
        char *slash = strrchr(path, '\\');
        if (slash) strcpy(slash + 1, "ninjaheroes.log");
        g_log = fopen(path, "w");
        mlog("Ninja Heroes DLL geladen (EXE-Basis %p)", g_base);
        AddVectoredExceptionHandler(1, nh_crash_veh); /* v72b */
        apply_patches();
    }
    return TRUE;
}
