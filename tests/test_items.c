/* Offline-Test DLL v34: Item-Liste (start_item.swf) - Inventar/Startpaket, Registrierung der Function-Variablen,
   Daten-Rueckrufe mit nachgebautem Scaleform-Objekt-Interface. */
#define DllMain DllMain_unused
#include "C:/Users/DEIN_NAME/Desktop/NSUNS4 Engine/ninja_heroes/dll/ninjaheroes.c"
#undef DllMain
#include <stdlib.h>

static void put_jmp(uint8_t *at, void *fn) { at[0]=0x48; at[1]=0xb8; memcpy(at+2,&fn,8); at[10]=0xff; at[11]=0xe0; }
#define CHK(c) do { if (!(c)) { printf("  Bedingung falsch (Zeile %d): %s\n", __LINE__, #c); ok = 0; } } while (0)

/* ---- nachgebautes Scaleform-Objekt: bis zu 24 Member (Name -> Wert) ---- */
typedef struct { char name[24][40]; GfxVal val[24]; char str[24][256]; int n; } FObj;
static FObj f_root, f_elem[8], f_ldr[8];
static FObj *f_arr_items; static int f_arr_n;
static FObj *fobj_slot(FObj *o, const char *name) {
    for (int i = 0; i < o->n; i++) if (!strcmp(o->name[i], name)) return (FObj *)(intptr_t)i;
    strcpy(o->name[o->n], name);
    return (FObj *)(intptr_t)o->n++;
}
static char f_set(void *iface, void *data, const char *name, GfxVal *v, char isd) {
    (void)iface; (void)isd;
    FObj *o = data; int i = (int)(intptr_t)fobj_slot(o, name);
    o->val[i] = *v;
    if ((v->type & 0x8f) == 6) { strncpy(o->str[i], v->v.s ? v->v.s : "", 255); o->val[i].v.s = o->str[i]; }
    return 1;
}
static char f_get(void *iface, void *data, const char *name, GfxVal *out, char isd) {
    (void)iface; (void)isd; FObj *o = data;
    for (int i = 0; i < o->n; i++) if (!strcmp(o->name[i], name)) { *out = o->val[i]; return 1; }
    return 0;
}
static unsigned f_size(void *iface, void *data) { (void)iface; (void)data; return (unsigned)f_arr_n; }
static char f_elemget(void *iface, void *data, unsigned i, GfxVal *out);
static void f_rel(void *iface, GfxVal *v, void *d) { (void)iface; (void)v; (void)d; }
static void *f_iface_vt[16];
static void *f_iface = f_iface_vt; /* Objekt-Interface: erstes Feld = Vtable */
static char f_elemget(void *iface, void *data, unsigned i, GfxVal *out) {
    (void)iface; (void)data;
    gv(out, 8); out->iface = &f_iface; out->v.i = (int64_t)(intptr_t)&f_arr_items[i];
    return 1;
}
static const GfxVal *fget(FObj *o, const char *name) {
    for (int i = 0; i < o->n; i++) if (!strcmp(o->name[i], name)) return &o->val[i];
    return NULL;
}
/* ---- nachgebaute EXE-Funktionen ---- */
static uint8_t f_head[0x40], f_node[0x40], f_film[8];
static uint32_t f_hash(const char *s) { (void)s; return 0x5151; }
static FObj f_gauge; /* v46: _root.all_nut.all_gauge_1p (gauge_p.swf) */
static int f_vis2 = 1, f_vis2_read; /* v47: _root.all_nut.all_gauge_2p.visible */
static void f_getobj(void *film, GfxVal *out, const char *path) {
    if (film == f_film && !strcmp(path, "_root.all_nut.all_gauge_1p")) { gv(out, 8); out->iface = &f_iface; out->v.i = (int64_t)(intptr_t)&f_gauge; }
    if (film == f_film && !strcmp(path, "_root.all_nut.all_gauge_1p.all_ckr")) { gv(out, 10); out->iface = &f_iface; out->v.i = 2; }
    if (film == f_film && !strcmp(path, "_root.all_nut")) { gv(out, 8); out->iface = &f_iface; out->v.i = (int64_t)(intptr_t)&f_root; }
    if (film == f_film && !strcmp(path, "_root.all_nut.all_list")) { gv(out, 10); out->iface = &f_iface; out->v.i = 1; }
    if (film == f_film && !strcmp(path, "_root.all_nut.m_useItemString")) gv_str(out, "Items");
    if (film == f_film && !strcmp(path, "_root.all_nut.all_gauge_2p.visible")) { gv_bool(out, f_vis2); f_vis2_read++; }
}
static void *fn_handler; static void f_mkfn(void *film, GfxVal *out, void *h, void *ud) {
    (void)film; fn_handler = h; gv(out, 8); out->v.i = (int64_t)(intptr_t)ud; out->aux = 0x77;
}
static void f_gvfree(GfxVal *g) { (void)g; }
static void f_num(GfxVal *g, double d) { gv_num(g, d); }
static char f_strbuf[256];
static void f_str(GfxVal *g, const char *s) { strncpy(f_strbuf, s, 255); gv_str(g, f_strbuf); }
static uint8_t f_msgent[0x20]; static char f_name[64], f_desc[64];
static uint8_t *f_msg(void *mgr, const char *key) {
    (void)mgr; snprintf(f_name, sizeof f_name, "Name(%s)", key); snprintf(f_desc, sizeof f_desc, "Text(%s)", key);
    *(char **)(f_msgent + 0x10) = f_name; *(char **)(f_msgent + 0x18) = f_desc; return f_msgent;
}
static uint8_t *f_msgcrcent(void *mgr, uint32_t c) {
    (void)mgr; snprintf(f_name, sizeof f_name, "A(%08x)", c); snprintf(f_desc, sizeof f_desc, "B(%08x)", c);
    *(char **)(f_msgent + 0x10) = f_name; *(char **)(f_msgent + 0x18) = f_desc; return f_msgent;
}
static const char *f_msgkey(const char *k) { static char b[64]; snprintf(b, sizeof b, "K(%s)", k); return b; }
static const char *f_msgcrc(uint32_t c) { static char b[64]; snprintf(b, sizeof b, "C(%08x)", c); return b; }
static void *f_alloc(size_t n, const char *f, int l) { (void)f; (void)l; return calloc(1, n); }
static int ui_dtor_n; static void f_uidtor(void *ui, int fl) { (void)ui; (void)fl; ui_dtor_n++; }
static void *f_ui_vt[4] = {(void *)f_uidtor};
static void f_uictor(uint8_t *ui) { *(void **)ui = f_ui_vt; *(uint8_t **)(ui + 0x30) = f_head; }
static void *f_mkfilm(void *ui, void **h, const char *p, int a, int b, int c) { (void)ui; (void)p; (void)a; (void)b; (void)c; *h = NULL; return NULL; }
static void f_rel_h(void *h) { (void)h; }
static int f_loaded(void *l, const char *p) { (void)l; (void)p; return 1; }
static char init_fn[32]; static double init_arg = -9;
static char hud_log[2048]; /* v46: Aufrufe an gauge_p.swf "Objekt.Funktion(Wert);" */
static char pad_calls[128]; /* v79 */
static void f_invoke(void *ui, const char *path, const char *obj, const char *fn, void *res, GfxVal *args, int n) {
    (void)ui; (void)res;
    if (!strcmp(path, HUD_PATH)) {
        char b[160], v[48] = "";
        if (n && (args[0].type & 0x8f) == 2) snprintf(v, sizeof v, "%s", args[0].v.i ? "true" : "false");
        else if (n && (args[0].type & 0x8f) == 5) snprintf(v, sizeof v, "%g", args[0].v.d);
        else if (n && (args[0].type & 0x8f) == 6) snprintf(v, sizeof v, "%s", args[0].v.s);
        snprintf(b, sizeof b, "%s.%s(%s);", strncmp(obj, HUD_GAUGE, strlen(HUD_GAUGE)) ? "nut" : obj + strlen(HUD_GAUGE) - 12, fn, v);
        if (strlen(hud_log) + strlen(b) < sizeof hud_log) strcat(hud_log, b);
        if (!strcmp(obj, "_root.all_nut") && !strcmp(fn, "Initialize") && n && (args[0].type & 0x8f) == 2 && args[0].v.i == 1)
            f_vis2 = 0; /* wie das ABC: nur bei true */
        return;
    }
    if (!strcmp(fn, "SetUpKeyHelp") || !strcmp(fn, "EnablePad")) { strcat(pad_calls, fn); strcat(pad_calls, ";"); return; } /* v79 */
    strcpy(init_fn, fn); if (n) init_arg = args[0].v.d;
}
/* v46: Figuren-Tabelle [[0x21d7490]+0x20] -> Gesicht (0x598420) / Name (0x598660) */
static const char *f_face(void *tbl, int chara, int costume) {
    (void)tbl; return chara == 46 && costume == 0 ? "1nrt00" : chara == 47 && costume == 3 ? "1ssk03" : NULL; }
static const char *f_cname(void *tbl, int chara, int costume) { (void)tbl; return chara == 46 && costume == 0 ? "1nrt" : NULL; }
static int f_bool_n = -1; static void f_bool(GfxVal *g, char b) { gv_bool(g, b); f_bool_n = b; }
static void f_unload(void *ui, const char *p) { (void)ui; (void)p; }

static void call_fn(int idx, GfxVal *ret, GfxVal *args, unsigned n) {
    uint8_t p[0x40] = {0};
    *(GfxVal **)p = ret; *(GfxVal **)(p + 0x20) = args; *(uint32_t *)(p + 0x28) = n; *(intptr_t *)(p + 0x30) = idx;
    void **vt = *(void ***)fn_handler;
    ((void (*)(void *, uint8_t *))vt[1])(fn_handler, p);
}

static void f_uiset_nop(void *u, const char *p, const char *o, const char *m, void *v) { (void)u; (void)p; (void)o; (void)m; (void)v; } /* v68 */
int main(void) {
    int ok = 1;
    g_log = stdout;
    remove("ninjaheroes_save.txt");
    FILE *sf = fopen("ninjaheroes_save.txt", "w"); fprintf(sf, "# test\nlevel.1nrt=5\ngewaehlt=46\n"); fclose(sf);
    uint8_t *mem = VirtualAlloc(NULL, 0x23400000, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE);
    if (!mem) return 1;
    g_base = mem;
    static uint8_t msgmgr[8]; *(void **)(mem + 0x2335d20) = msgmgr;
    put_jmp(mem + 0x127c020, (void *)f_hash); put_jmp(mem + 0xea5d40, (void *)f_getobj); put_jmp(mem + 0xea5d00, (void *)f_mkfn);
    put_jmp(mem + 0x106500, (void *)f_gvfree); put_jmp(mem + 0x10d7c0, (void *)f_num); put_jmp(mem + 0x1a6780, (void *)f_str);
    put_jmp(mem + 0x10b7460, (void *)f_msg); put_jmp(mem + 0x10b73a0, (void *)f_msgcrcent); put_jmp(mem + 0x109b0c0, (void *)f_msgkey); put_jmp(mem + 0x109b080, (void *)f_msgcrc);
    put_jmp(mem + RVA_GAME_ALLOC, (void *)f_alloc); put_jmp(mem + 0x72b060, (void *)f_uictor); put_jmp(mem + 0x72b870, (void *)f_mkfilm);
    put_jmp(mem + 0xea5e70, (void *)f_rel_h); put_jmp(mem + 0xc0f9a0, (void *)f_loaded); put_jmp(mem + 0x72c5d0, (void *)f_invoke); put_jmp(mem + 0x72c850, (void *)f_uiset_nop); /* v68 */
    put_jmp(mem + 0x72bb50, (void *)f_unload);
    f_iface_vt[4] = (void *)f_get; f_iface_vt[2] = (void *)f_rel; f_iface_vt[5] = (void *)f_set; f_iface_vt[9] = (void *)f_size; f_iface_vt[12] = (void *)f_elemget;
    /* Film-Verzeichnis [ui+0x30]: Kopf (nil) -> ein Knoten mit Schluessel 0x5151 */
    f_head[0x19] = 1; *(uint8_t **)(f_head + 8) = f_node;
    *(uint8_t **)f_node = f_head; *(uint8_t **)(f_node + 0x10) = f_head; f_node[0x24] = 1;
    *(uint32_t *)(f_node + 0x20) = 0x5151; *(void **)(f_node + 0x30) = f_film;
    g_mm.loader = (void *)1;

    printf("--- 1. Oeffnen, Startpaket, Funktionen setzen\n");
    CHK(it_open() == 1 && g_it.state == 1);
    CHK(g_inv_loaded && g_ryo == NH_START_RYO && g_inv[inv_find("BATTLE_ITEM76")] == 3 && g_inv[inv_find("COSTUME_MATERIAL_001")] == 2);
    CHK(it_step() == 1 && g_it.state == 1 && !init_fn[0]);                     /* v35: erst nach 2 Bildern */
    CHK(it_step() == 1 && g_it.state == 1 && !init_fn[0]);
    CHK(it_step() == 1 && g_it.state == 2 && !strcmp(init_fn, "Initialize") && init_arg == 0.0);
    CHK(f_root.n == IT_FN_N && fn_handler == &g_it_handler);
    for (int i = 0; i < IT_FN_N; i++) CHK(!strcmp(f_root.name[i], IT_FN[i]) && f_root.val[i].v.i == i);

    printf("--- 1b. Item-Tabelle (v43: Storm-4-Texte/-Regeln)\n");
    {
        int per_tab[4] = {0}, bad = 0;
        for (int i = 0; i < NH_ITEM_COUNT; i++) {
            const NhItem *it = &NH_ITEMS[i];
            per_tab[it->tab < 4 ? it->tab : 0]++;
            if (!it->name[0] || it->tab > 3) bad++;
            if (it->tab && (!it->desc[0] || strstr(it->desc, "<string"))) bad++;
            if (it->tab == 1 && strcmp(it->icon, "up_atk1") && strcmp(it->icon, "up_dif1") && strcmp(it->icon, "up_ckr1") &&
                strcmp(it->icon, "up_sts2")) bad++;
            if (it->tab == 1 && (strncmp(it->id, "EXPEND_ITEM_", 12) || it->file[0])) bad++;
            if (it->tab == 2 && (strcmp(it->icon, "key_item") || it->file[0])) bad++;
            if (it->tab == 3 && (strncmp(it->file, "icon_item2/mtr_", 15) || strcmp(it->icon, it->file))) bad++;
            if (it->tab == 0 && strncmp(it->id, "BATTLE_ITEM", 11)) bad++;
            if (it->tab == 0 && it->icon[0]) bad++;
        }
        printf("  %d Items: Liste 0/1/2/3 = %d/%d/%d/%d, Fehler %d\n", NH_ITEM_COUNT, per_tab[0], per_tab[1], per_tab[2],
               per_tab[3], bad);
        CHK(bad == 0 && per_tab[1] == 9 && per_tab[2] == 19 && per_tab[3] == 20 && per_tab[0] == 29);
        int w = inv_find("BATTLE_ITEM76"), k = inv_find("EXPEND_ITEM_036"), m = inv_find("COSTUME_MATERIAL_001");
        CHK(w >= 0 && !strcmp(NH_ITEMS[w].name, "Wundsalbe") && NH_ITEMS[w].tab == 0); /* Kampf-Item: wie S4 nicht gelistet */
        CHK(k >= 0 && !strcmp(NH_ITEMS[k].name, "Kraftmahlzeit") && !strcmp(NH_ITEMS[k].icon, "up_atk1"));
        CHK(m >= 0 && !strcmp(NH_ITEMS[m].name, "Bronze-Kunai") &&
            strstr(NH_ITEMS[m].desc, "Ein Schatz aus <color red>Bronze</color>, der nach Kunai aussieht."));
        CHK(inv_find("BATTLE_ITEM151") < 0 && inv_find("COSTUME_MATERIAL_021") < 0);   /* ohne Storm-4-Namen/Bild */
        CHK(!strcmp(NH_TXT_IMP, "Schl\xc3\xbc" "sselitem") && !strcmp(NH_TXT_NUM, "Anzahl"));
    }
    printf("--- 2. Rueckrufe\n");
    GfxVal r, a[2];
    gv(&r, 0); call_fn(5, &r, NULL, 0); CHK((r.type & 0x8f) == 5 && r.v.d == 1); /* Verbrauch: nur Kraftmahlzeit */
    gv(&r, 0); call_fn(7, &r, NULL, 0); CHK(r.v.d == 0);                      /* Wertvoll: leer */
    gv(&r, 0); call_fn(9, &r, NULL, 0); CHK(r.v.d == 1);                      /* Material: 1 */
    static const char *const HEAD[5] = {"Items", "Anzahl", "Verbrauchs-Item", "Schl\xc3\xbc" "sselitem", "Ninja-Schatz"};
    for (int h = 0; h < 5; h++) { gv(&r, 0); call_fn(h, &r, NULL, 0); CHK((r.type & 0x8f) == 6 && !strcmp(r.v.s, HEAD[h])); }
    memset(f_elem, 0, sizeof f_elem); f_arr_items = f_elem; f_arr_n = 7;
    gv_num(&a[0], 0); gv(&a[1], 9); a[1].iface = &f_iface; a[1].v.i = 1;
    call_fn(6, NULL, a, 2);
    const GfxVal *v = fget(&f_elem[0], "itemName");
    printf("  Eintrag 0: %s / %.40s / %g / %s\n", v ? v->v.s : "?", fget(&f_elem[0], "itemDescription")->v.s,
           fget(&f_elem[0], "itemNum")->v.d, fget(&f_elem[0], "itemIconLabelName")->v.s);
    CHK(v && !strcmp(v->v.s, "Kraftmahlzeit") && fget(&f_elem[0], "itemNum")->v.d == 1);
    CHK(!strncmp(fget(&f_elem[0], "itemDescription")->v.s, "Eine Konoha-Mahlzeit", 20));
    CHK(!strcmp(fget(&f_elem[0], "itemIconLabelName")->v.s, "up_atk1"));
    CHK(fget(&f_elem[0], "itemId")->v.d == inv_find("EXPEND_ITEM_036"));
    CHK(fget(&f_elem[1], "itemId")->v.d == -1 && !strcmp(fget(&f_elem[1], "itemIconLabelName")->v.s, "none")); /* leer */
    CHK(fget(&f_elem[0], "isUse")->v.i == 0 && fget(&f_elem[0], "isFileName")->v.i == 0);
    memset(f_elem, 0, sizeof f_elem);
    gv_num(&a[0], 0); call_fn(10, NULL, a, 2);                                  /* Material-Daten */
    v = fget(&f_elem[0], "itemName");
    printf("  Material 0: %s / %g / %s\n", v ? v->v.s : "?", fget(&f_elem[0], "itemNum")->v.d,
           fget(&f_elem[0], "itemIconLabelName")->v.s);
    CHK(v && !strcmp(v->v.s, "Bronze-Kunai") && fget(&f_elem[0], "itemNum")->v.d == 2);
    CHK(fget(&f_elem[0], "isFileName")->v.i == 1 && strstr(fget(&f_elem[0], "itemDescription")->v.s, "der nach Kunai aussieht"));
    memset(f_ldr, 0, sizeof f_ldr); f_arr_items = f_ldr; f_arr_n = 1;
    gv_num(&a[0], 3); call_fn(11, NULL, a, 2);                                  /* Material-Symbole */
    CHK(!strcmp(fget(&f_ldr[0], "itemIconName")->v.s, "icon_item2/mtr_1_1.xfbin") && fget(&f_ldr[0], "isFileName")->v.i == 1);
    CHK(fget(&f_ldr[0], "itemId")->v.d == inv_find("COSTUME_MATERIAL_001"));
    CHK(g_it.rows == 1 && it_step() == 1 && g_it.rows == 0);                    /* v43: Zeilen-Diagnose laeuft einmal */
    /* v79: leerer Reiter (Schluesselitem) - SetErrorEnter(true) -> im naechsten Bild Tastenhilfe + Steuerung wieder an */
    pad_calls[0] = 0;
    gv_bool(&a[0], 1); call_fn(17, NULL, a, 1);
    gv_bool(&a[0], 1); call_fn(12, NULL, a, 1);
    CHK(g_it.err == 1 && !pad_calls[0]);
    CHK(it_step() == 1 && g_it.err == 0 && !strcmp(pad_calls, "SetUpKeyHelp;EnablePad;") && g_it.state == 2);
    pad_calls[0] = 0;
    CHK(it_step() == 1 && !pad_calls[0]);                                     /* nur einmal */
    printf("  leerer Reiter: Steuerung wieder an\n");

    printf("--- 3. Schliessen, zurueck ins Startmenue\n");
    gv_num(&a[0], 1); call_fn(14, NULL, a, 1);
    CHK(it_step() == 0 && g_it.state == 0 && g_it.ui == NULL && ui_dtor_n == 1 && g_st.reopen == 1);

    printf("--- 4. Speicherdatei: alte Zeilen bleiben, Items/Ryo einmal\n");
    char line[256]; int lv = 0, gw = 0, ryo = 0, it76 = 0, pack = 0;
    sf = fopen("ninjaheroes_save.txt", "r");
    while (fgets(line, sizeof line, sf)) {
        lv += !strcmp(line, "level.1nrt=5\n"); gw += !strcmp(line, "gewaehlt=46\n");
        ryo += !strncmp(line, "ryo=", 4); it76 += !strcmp(line, "item.BATTLE_ITEM76=3\n"); pack += !strcmp(line, "startpaket=1\n");
    }
    fclose(sf);
    CHK(lv == 1 && gw == 1 && ryo == 1 && it76 == 1 && pack == 1);
    g_inv_loaded = 0; inv_load();                                               /* zweites Laden: kein neues Startpaket */
    CHK(g_ryo == NH_START_RYO && g_inv[inv_find("BATTLE_ITEM76")] == 3);
    CHK(nh_load_choice() == 46 && g_nh_saved_costume == 0);                    /* alte Datei ohne Kostuem -> 0 */

    printf("--- 5. v46: Kostuem speichern/laden + Hub-Szene je Kostuem\n");
    nh_save_choice(47, 3);
    CHK(nh_load_choice() == 47 && g_nh_saved_costume == 3);
    nh_save_choice(46, 0);
    CHK(nh_load_choice() == 46 && g_nh_saved_costume == 0);                    /* neue Wahl setzt das Kostuem zurueck */
    nh_pick_hub_demo(47, 3); CHK(!strcmp(g_hub_demo, "nh_hub_1ssk_3") && !strcmp(g_hub_code, "1ssk") && g_hub_costume == 3);
    nh_pick_hub_demo(46, 2); CHK(!strcmp(g_hub_demo, "nh_hub_1nrt_2") && g_hub_chara == 46 && g_hub_costume == 2);
    nh_pick_hub_demo(46, 1); CHK(!strcmp(g_hub_demo, "nh_hub_1nrt") && g_hub_costume == 0);   /* ohne Szene: Grundfigur */
    nh_pick_hub_demo(999, 1); CHK(!strcmp(g_hub_demo, "nh_hub_1nrt") && g_hub_chara == 46 && g_hub_costume == 0);
    for (int i = 0; i < NH_COSTUME_N; i++) CHK(nh_costume[i].costume > 0 && nh_costume[i].model[0]);
    for (int i = 0; i < NH_MOTION_N; i++) /* v74: Erwachsene (run > 0) gehen teils mit langsamem Rennen -> schneller */
        CHK(nh_motion[i].walk > 0.2f && nh_motion[i].walk < (nh_motion[i].run > 0.0f ? 15.0f : 2.0f) && nh_motion[i].duel > 5.0f);
    for (int i = 0; i < NH_MOTION_N; i++) /* v48: Sprint = Duell-Rennen 3x langsamer, eigene Datei */
        CHK(nh_motion[i].spr_frames >= 15 && nh_motion[i].spr_frames <= 120 && strstr(nh_motion[i].spr_anm, "nhspr0") &&
            strstr(nh_motion[i].spr_file, "spr.xfbin"));

    printf("--- 6. v46: Lebensanzeige (gauge_p) wie im Duell\n");
    {
        static uint8_t glob[0x40], tbl[8];
        *(uint8_t **)(mem + 0x21d7490) = glob; *(uint8_t **)(glob + 0x20) = tbl;
        put_jmp(mem + 0x598420, (void *)f_face); put_jmp(mem + 0x598660, (void *)f_cname); put_jmp(mem + 0x1091b0, (void *)f_bool);
        g_mm_nocheck = 1; g_mm.ok = 1;
        nh_pick_hub_demo(46, 0); g_fl.chakra = 1.0f;
        int d0 = ui_dtor_n;
        hud_step(0); CHK(g_hud.state == 1 && g_hud.ui != NULL);                 /* Film angelegt */
        hud_step(0); CHK(g_hud.state == 1 && !hud_log[0]);                      /* erst nach 2 Bildern */
        hud_step(0); CHK(g_hud.state == 2);
        printf("  Aufrufe: %s\n", hud_log);
        { static const char H0[] = "nut.Initialize(true);all_gauge_1p.Initialize();"; CHK(!strncmp(hud_log, H0, sizeof H0 - 1)); }
        CHK(f_vis2 == 0 && f_vis2_read == 1);                                    /* v47: nur EINE Anzeige (2P aus) */
        CHK(strstr(hud_log, "all_gauge_1p.SetEnableKawarimiGauge(false);all_gauge_1p.SetEnableTeamGauge(false);"
                            "all_gauge_1p.SetEnableAwakeGauge(false);all_gauge_1p.all_life.SetLifeRateNonDelay(1);"));
        CHK(strstr(hud_log, "all_gauge_1p.all_life.Initialize();all_gauge_1p.all_ckr.Initialize();"));
        CHK(strstr(hud_log, "all_ckr.SetChakraRateNonDelay(1);") && fn_handler == &g_hud_handler && f_gauge.n == 5);
        for (int i = 0; i < 5; i++) CHK(!strcmp(f_gauge.name[i], HUD_FN[i]) && f_gauge.val[i].v.i == i);
        GfxVal hr, ha[2];
        gv_num(&ha[0], 0); gv_num(&ha[1], 0);
        gv(&hr, 0); call_fn(0, &hr, ha, 2); CHK((hr.type & 0x8f) == 6 && !strcmp(hr.v.s, "1nrt00"));
        gv(&hr, 0); call_fn(2, &hr, ha, 2); CHK(!strcmp(hr.v.s, "1nrt"));
        gv(&hr, 0); call_fn(1, &hr, ha, 2); CHK((hr.type & 0x8f) == 6 && !strcmp(hr.v.s, ""));
        gv(&hr, 0); call_fn(3, &hr, ha, 1); CHK(!strcmp(hr.v.s, "btn_l2"));
        gv(&hr, 0); call_fn(4, &hr, ha, 1); CHK(f_bool_n == 0 && (hr.type & 0x8f) == 2);
        gv(&ha[1], 3); ha[1].v.i = 1;                                            /* Team-Platz 1 (int): leer */
        gv(&hr, 0); call_fn(0, &hr, ha, 2); CHK(!strcmp(hr.v.s, ""));
        g_hub_chara = 47; g_hub_costume = 2; CHK(!strcmp(hud_icon(0), "") && !strcmp(hud_icon(1), "")); /* unbekannt: leer, kein Absturz */
        g_hub_costume = 3; CHK(!strcmp(hud_icon(0), "1ssk03"));
        g_hub_chara = 46; g_hub_costume = 2; CHK(!strcmp(hud_icon(0), "1nrt00"));              /* Kostuem ohne Bild -> Grundfigur */
        hud_log[0] = 0; g_fl.chakra = 0.5f; hud_step(0); CHK(!strcmp(hud_log, "all_gauge_1p.all_ckr.SetChakraRateNonDelay(0.5);"));
        hud_log[0] = 0; hud_step(0); CHK(!hud_log[0]);                           /* unveraendert: kein Aufruf */
        hud_log[0] = 0; hud_step(1); CHK(!strcmp(hud_log, "nut.gotoAndPlay(out);"));
        for (int i = 0; i < 29; i++) hud_step(1);
        CHK(strstr(hud_log, "nut.SetVisible(false);") && !strstr(hud_log, "SetVisible(true)"));
        hud_log[0] = 0; hud_step(0); CHK(!strcmp(hud_log, "nut.SetVisible(true);nut.gotoAndPlay(in);"));
        int hb = g_bh.hub && g_bh.ui != NULL; /* v68: Spielername-Film im Hub */
        printf("  Hub-Name-Film: %s\n", hb ? "angelegt" : "nicht angelegt");
        CHK(hb);
        hud_free(); CHK(g_hud.state == 0 && !g_hud.ui && ui_dtor_n == d0 + 1 + hb && !g_bh.ui && !g_bh.on);
    }
    printf("--- 7. v46: Sprint-Chakra (8 s leer, gesperrt, 4 s voll)\n");
    {
        int64_t step = (int64_t)(0.1 * fl_qpf());
        g_fl.chakra = 1.0f; g_fl.ck_lock = 0;
        int n = 0;
        while (!g_fl.ck_lock && n < 200) { g_fl.ck_t = fl_qpc() - step; fl_chakra(1); n++; }
        printf("  leer nach %d x 0,1 s\n", n);
        CHK(g_fl.ck_lock && g_fl.chakra == 0.0f && n >= 79 && n <= 81);
        n = 0;
        while (g_fl.ck_lock && n < 200) { g_fl.ck_t = fl_qpc() - step; fl_chakra(0); n++; }
        printf("  voll nach %d x 0,1 s\n", n);
        CHK(!g_fl.ck_lock && g_fl.chakra == 1.0f && n >= 39 && n <= 41);
        g_fl.ck_t = fl_qpc() - 100 * step; fl_chakra(1); CHK(g_fl.chakra > 0.98f); /* Pause (z. B. Ladezeit): max. 0,1 s */
    }
    printf(ok ? "ALLE TESTS OK\n" : "FEHLER\n");
    return !ok;
}
