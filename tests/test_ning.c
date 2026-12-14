/* Offline-Test DLL v52: Ninja-Werkzeuge bearbeiten (Storm-4-start_ning als start_nin4.gfx) - Startmenue-Punkt 1,
   Kopfzeile (kleine Kopfzeile + Text-Titel 29), 7 all_nut-Funktionen wie NSUNS4 0x632c3c, Liste/Palette (nachgebautes
   Scaleform-Objekt-Interface), Palette zurueckschreiben + Speicherdatei, Schliessen -> Startmenue. Bauen (im Ordner
   ninja_heroes):
     x86_64-w64-mingw32-gcc -O2 -Wall -Wextra -Idll -o tests/test_ning.exe tests/test_ning.c -lm
   Starten im Ordner tests: ./test_ning.exe -> "ALLE TESTS OK" */
#define DllMain DllMain_unused
#include "C:/Users/DEIN_NAME/Desktop/NSUNS4 Engine/ninja_heroes/dll/ninjaheroes.c"
#undef DllMain
#include <stdlib.h>

static void put_jmp(uint8_t *at, void *fn) { at[0]=0x48; at[1]=0xb8; memcpy(at+2,&fn,8); at[10]=0xff; at[11]=0xe0; }
static int ok = 1;
#define CHK(c) do { if (!(c)) { printf("  Bedingung falsch (Zeile %d): %s\n", __LINE__, #c); ok = 0; } } while (0)

/* ---- nachgebautes Scaleform-Objekt ---- */
typedef struct { char name[32][40]; GfxVal val[32]; char str[32][256]; int n; } FObj;
static FObj f_nut, f_item[NG_DISP + 2], f_pal[NG_PAL];
static int fobj_slot(FObj *o, const char *name) {
    for (int i = 0; i < o->n; i++) if (!strcmp(o->name[i], name)) return i;
    strcpy(o->name[o->n], name);
    return o->n++;
}
static char f_set(void *iface, void *data, const char *name, GfxVal *v, char isd) {
    (void)iface; (void)isd;
    FObj *o = data; int i = fobj_slot(o, name);
    o->val[i] = *v;
    if ((v->type & 0x8f) == 6) { strncpy(o->str[i], v->v.s ? v->v.s : "", 255); o->val[i].v.s = o->str[i]; }
    return 1;
}
static char f_get(void *iface, void *data, const char *name, GfxVal *out, char isd) {
    (void)iface; (void)isd; FObj *o = data;
    for (int i = 0; i < o->n; i++) if (!strcmp(o->name[i], name)) { *out = o->val[i]; return 1; }
    return 0;
}
static void *f_iface_vt[16];
static void *f_iface = f_iface_vt;
static unsigned elem_max[3] = {0, NG_DISP + 2, NG_PAL}; /* Feldgroesse je Feld (1 m_ItemInfo, 2 m_PaletteInfo) */
static char f_elemget(void *iface, void *data, unsigned i, GfxVal *out) {
    (void)iface;
    int arr = (int)(intptr_t)data;
    if (arr < 1 || arr > 2 || i >= elem_max[arr]) return 0;
    gv(out, 8); out->iface = &f_iface; out->v.i = (int64_t)(intptr_t)(arr == 1 ? &f_item[i] : &f_pal[i]);
    return 1;
}
static void f_rel(void *iface, GfxVal *v, void *d) { (void)iface; (void)v; (void)d; }
static const GfxVal *fget(FObj *o, const char *name) {
    for (int i = 0; i < o->n; i++) if (!strcmp(o->name[i], name)) return &o->val[i];
    static GfxVal none; gv(&none, 0); return &none;
}
static const char *fstr(FObj *o, const char *name) { const GfxVal *v = fget(o, name); return (v->type & 0x8f) == 6 ? v->v.s : "(kein Text)"; }
static void set_str(FObj *o, const char *name, const char *s) { GfxVal v; gv_str(&v, s); f_set(NULL, o, name, &v, 0); }
static void set_null(FObj *o, const char *name) { GfxVal v; gv(&v, 1); f_set(NULL, o, name, &v, 0); }
/* ---- Filme ---- */
typedef struct { uint8_t head[0x40], node[0x40]; int kind, ready; } FFilm; /* kind 3 = start_nin4 */
static FFilm f_pool[16]; static int f_pool_n;
static int ui_ctor_n, ui_dtor_n, film_n, unload_ng;
static uint32_t f_hash(const char *s) { (void)s; return 0x5151; }
static void f_uidtor(void *ui, int fl) { (void)ui; (void)fl; ui_dtor_n++; }
static void *f_ui_vt[4] = {(void *)f_uidtor};
static void f_uictor(uint8_t *ui) {
    FFilm *F = &f_pool[f_pool_n++ % 16];
    memset(F, 0, sizeof *F);
    F->head[0x19] = 1; *(uint8_t **)(F->head + 8) = F->node;
    *(uint8_t **)F->node = F->head; *(uint8_t **)(F->node + 0x10) = F->head; F->node[0x24] = 1;
    *(uint32_t *)(F->node + 0x20) = 0x5151; *(void **)(F->node + 0x30) = F;
    *(void **)ui = f_ui_vt; *(uint8_t **)(ui + 0x30) = F->head; *(FFilm **)(ui + 0x58) = F;
    ui_ctor_n++;
}
static void *f_mkfilm(uint8_t *ui, void **h, const char *p, int a, int b, int c) {
    FFilm *F = *(FFilm **)(ui + 0x58);
    if (a == 1 && b == 4 && c == 0 && !strcmp(p, NG_PATH)) F->kind = 3;
    film_n++; *h = NULL; return NULL;
}
static void f_rel_h(void *h) { (void)h; }
static int f_loaded_val = 1;
static int f_loaded(void *l, const char *p) { (void)l; (void)p; return f_loaded_val; }
static void f_unload(void *ui, const char *p) { (void)ui; unload_ng += !strcmp(p, NG_PATH); }
static void f_getobj(FFilm *F, GfxVal *out, const char *path) {
    gv(out, 0);
    if (!F->ready || F->kind != 3) return;
    if (!strcmp(path, "_root.all_nut")) { gv(out, 8); out->iface = &f_iface; out->v.i = (int64_t)(intptr_t)&f_nut; }
    if (!strcmp(path, "_root.all_nut.all_ning")) { gv(out, 10); out->iface = &f_iface; out->v.i = 1; }
}
static void *fn_handler;
static void f_mkfn(void *film, GfxVal *out, void *h, void *ud) {
    (void)film; fn_handler = h; gv(out, 8); out->v.i = (int64_t)(intptr_t)ud; out->aux = 0x77;
}
static void f_gvfree(GfxVal *g) { (void)g; }
static void f_num(GfxVal *g, double d) { gv_num(g, d); }
static char f_strbuf[256];
static void f_str(GfxVal *g, const char *s) { strncpy(f_strbuf, s, 255); gv_str(g, f_strbuf); }
static void *f_alloc(size_t n, const char *f, int l) { (void)f; (void)l; return calloc(1, n); }
static char calls[1024];
static void f_invoke(void *ui, const char *path, const char *obj, const char *fn, void *res, GfxVal *args, int n) {
    (void)ui; (void)res;
    char b[96];
    snprintf(b, sizeof b, "%s:%s", !strcmp(path, NG_PATH) ? "N" : "?", fn);
    if (n == 1 && args[0].type == 2) strcat(b, args[0].v.i ? "(true)" : "(false)");
    else if (n) strcat(b, "(..)");
    strcat(b, ";");
    if (!strcmp(obj, NG_PAD_BASE) && !n) { strcat(calls, "PAD:"); strcat(calls, b); return; } /* v78 */
    if (strcmp(obj, "_root.all_nut")) strcat(calls, "OBJ?");
    if (strlen(calls) + strlen(b) < sizeof calls) strcat(calls, b);
}
/* ---- Kopfzeile ---- */
static char xh[1024];
static void f_xh_init(void *o, int n) { (void)o; char b[32]; sprintf(b, "Init%d;", n); strcat(xh, b); }
static void f_xh_title(void *o, int n) { (void)o; char b[32]; sprintf(b, "Title%d;", n); strcat(xh, b); }
static void f_xh_ttxt(void *o, int n) { (void)o; char b[32]; sprintf(b, "Txt%d;", n); strcat(xh, b); }
static void f_xh_money(void *o, int m, int d) { (void)o; char b[48]; sprintf(b, "Money%d,%d;", m, d); strcat(xh, b); }
static void f_xh_kp(void *o, int m, int d) { (void)o; (void)m; (void)d; } /* v68 SetBP/SetRank: nicht mitprotokolliert */
static void f_xh_in(void *o) { (void)o; strcat(xh, "In;"); }
static void f_xh_out(void *o) { (void)o; strcat(xh, "Out;"); }
/* ---- Startmenue (ccUiFlashAdvStartTop) wie test_ablauf ---- */
static int st_init, st_upd, st_fin, st_del; static uint8_t st_cb[0x60]; static void *st_vt[8];
static void f_st_dtor(void *o, int fl) { st_del++; if (fl & 1) free(o); }
static void f_st_upd(void *o) { (void)o; st_upd++; }
static void f_st_init(uint8_t *o, int a, int b, int c) { (void)a; (void)b; (void)c; st_init++; memset(st_cb, 0, sizeof st_cb);
    *(int *)(st_cb + 0x18) = -1; *(int *)(st_cb + 0x38) = -1; *(uint8_t **)(o + 0x50) = st_cb; }
static void f_st_fin(void *o) { (void)o; st_fin++; }
static void f_st_ctor(void *o) { st_vt[0] = (void *)f_st_dtor; st_vt[3] = (void *)f_st_upd; st_vt[4] = (void *)f_st_init; st_vt[5] = (void *)f_st_fin; *(void ***)o = st_vt; }
static WORD pad_btn;
static DWORD WINAPI f_xinput(DWORD u, void *st) {
    if (u) return ERROR_DEVICE_NOT_CONNECTED;
    NhPad *p = st; memset(p, 0, sizeof *p); p->buttons = pad_btn; return ERROR_SUCCESS; }

static void call_fn(int idx, GfxVal *ret, GfxVal *args, unsigned n) {
    uint8_t p[0x40] = {0};
    *(GfxVal **)p = ret; *(GfxVal **)(p + 0x20) = args; *(uint32_t *)(p + 0x28) = n; *(intptr_t *)(p + 0x30) = idx;
    void **vt = *(void ***)fn_handler;
    ((void (*)(void *, uint8_t *))vt[1])(fn_handler, p);
}
static void call_arr(int idx, int arr, int start) { /* GetItemData(start, m_ItemInfo) / Get/UpdataPalette(m_PaletteInfo) */
    GfxVal a[2];
    if (arr == 1) { gv_num(&a[0], start); gv(&a[1], 9); a[1].iface = &f_iface; a[1].v.i = 1; call_fn(idx, NULL, a, 2); }
    else { gv(&a[0], 9); a[0].iface = &f_iface; a[0].v.i = 2; call_fn(idx, NULL, a, 1); }
}
static void film_ready(void) { for (int i = 0; i < 16; i++) f_pool[i].ready = 1; }
static int count_lines_in(const char *file, const char *needle) {
    FILE *f = fopen(file, "r"); char line[256]; int n = 0;
    if (!f) return 0;
    while (fgets(line, sizeof line, f)) if (!strcmp(line, needle)) n++;
    fclose(f); return n;
}
static int count_prefix(const char *file, const char *pre) {
    FILE *f = fopen(file, "r"); char line[256]; int n = 0;
    if (!f) return 0;
    while (fgets(line, sizeof line, f)) n += !strncmp(line, pre, strlen(pre));
    fclose(f); return n;
}
static int id_of(const char *id) { int i = inv_find(id); if (i < 0) printf("  Item %s fehlt in NH_ITEMS\n", id); return i; }

int main(void) {
    g_log = stdout;
    remove("ninjaheroes_save.txt");
    FILE *sf = fopen("ninjaheroes_save.txt", "w");
    /* 9 Kampf-Items (Liste > 7 Zeilen), 1 Verbrauchs-Item; Palette mit Fehlern: Platz 1 nicht besessen, Platz 2 kein
       Kampf-Item, Platz 3 doppelt (= Platz 0), Platz 7 gibt es nicht */
    fprintf(sf, "# test\ngewaehlt=46\nstartpaket=1\nryo=777\nitem.BATTLE_ITEM76=3\nitem.BATTLE_ITEM77=1\n"
                "item.BATTLE_ITEM81=2\nitem.BATTLE_ITEM84=1\nitem.BATTLE_ITEM87=4\nitem.BATTLE_ITEM90=5\n"
                "item.BATTLE_ITEM93=99\nitem.BATTLE_ITEM144=6\nitem.BATTLE_ITEM150=7\nitem.EXPEND_ITEM_036=1\n"
                "palette.0=BATTLE_ITEM81\npalette.1=BATTLE_ITEM78\npalette.2=EXPEND_ITEM_036\npalette.3=BATTLE_ITEM81\n"
                "palette.7=BATTLE_ITEM76\n");
    fclose(sf);
    uint8_t *mem = VirtualAlloc(NULL, 0x23400000, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE);
    if (!mem) return 1;
    g_base = mem;
    put_jmp(mem + 0x127c020, (void *)f_hash); put_jmp(mem + 0xea5d40, (void *)f_getobj); put_jmp(mem + 0xea5d00, (void *)f_mkfn);
    put_jmp(mem + 0x106500, (void *)f_gvfree); put_jmp(mem + 0x10d7c0, (void *)f_num); put_jmp(mem + 0x1a6780, (void *)f_str);
    put_jmp(mem + RVA_GAME_ALLOC, (void *)f_alloc); put_jmp(mem + 0x72b060, (void *)f_uictor); put_jmp(mem + 0x72b870, (void *)f_mkfilm);
    put_jmp(mem + 0xea5e70, (void *)f_rel_h); put_jmp(mem + 0xc0f9a0, (void *)f_loaded); put_jmp(mem + 0x72c5d0, (void *)f_invoke);
    put_jmp(mem + 0x72bb50, (void *)f_unload);
    put_jmp(mem + RVA_XH_INIT, (void *)f_xh_init); put_jmp(mem + RVA_XH_TITLE, (void *)f_xh_title);
    put_jmp(mem + RVA_XH_TITLE_TXT, (void *)f_xh_ttxt); put_jmp(mem + RVA_XH_MONEY, (void *)f_xh_money); put_jmp(mem + RVA_XH_BP, (void *)f_xh_kp); put_jmp(mem + RVA_XH_RANK, (void *)f_xh_kp);
    put_jmp(mem + RVA_XH_IN, (void *)f_xh_in); put_jmp(mem + RVA_XH_OUT, (void *)f_xh_out);
    put_jmp(mem + 0x732810, (void *)f_st_ctor);
    f_iface_vt[4] = (void *)f_get; f_iface_vt[2] = (void *)f_rel; f_iface_vt[5] = (void *)f_set; f_iface_vt[12] = (void *)f_elemget;
    static uint8_t fake_hdr[0x98];
    g_mm_nocheck = 1; g_mm.ok = 1; g_mm.loader = (void *)1;
    g_fx.checked = 1; g_fx.ok = 1; g_fx.hdr = fake_hdr;
    p_get_state = f_xinput;
    nh_msg_init();
    int i, r;
    int b76 = id_of("BATTLE_ITEM76"), b77 = id_of("BATTLE_ITEM77"), b81 = id_of("BATTLE_ITEM81"), b84 = id_of("BATTLE_ITEM84");
    int b90 = id_of("BATTLE_ITEM90"), b93 = id_of("BATTLE_ITEM93"), b144 = id_of("BATTLE_ITEM144"), b150 = id_of("BATTLE_ITEM150");
    GfxVal ret;

    printf("--- 1. Speicherdatei: Palette laden (nur besessene Kampf-Items, keine Doppelten), Rest bleibt\n");
    inv_load();
    printf("  Palette: %d %d %d %d, %d Kampf-Items, %d Ryo\n", g_pal[0], g_pal[1], g_pal[2], g_pal[3], inv_count(0), g_ryo);
    CHK(g_pal[0] == b81 && g_pal[1] == -1 && g_pal[2] == -1 && g_pal[3] == -1 && inv_count(0) == 9 && g_ryo == 777);
    g_pal[1] = b93; inv_save();
    CHK(count_lines_in("ninjaheroes_save.txt", "palette.0=BATTLE_ITEM81\n") == 1);
    CHK(count_lines_in("ninjaheroes_save.txt", "palette.1=BATTLE_ITEM93\n") == 1 && count_prefix("ninjaheroes_save.txt", "palette.") == 2);
    CHK(count_lines_in("ninjaheroes_save.txt", "gewaehlt=46\n") == 1 && count_lines_in("ninjaheroes_save.txt", "# test\n") == 1);
    CHK(count_lines_in("ninjaheroes_save.txt", "item.BATTLE_ITEM93=99\n") == 1 && count_lines_in("ninjaheroes_save.txt", "ryo=777\n") == 1);
    g_inv_loaded = 0; memset(g_pal, 0x7f, sizeof g_pal); inv_load();
    CHK(g_pal[0] == b81 && g_pal[1] == b93 && g_pal[2] == -1 && g_pal[3] == -1);
    CHK(NG_FN_N == 7 && XH_TITLE_NING == 29 && !strcmp(NG_PATH, "data/ui/flash/FLASH_PLAT/start_ning/start_nin4.swf"));

    printf("--- 2. Startmenue Punkt 1 -> Ninja-Werkzeuge (kleine Kopfzeile, Text-Titel 29, ohne Ryo)\n");
    pad_btn = 0x0010; r = st_step(); pad_btn = 0;
    CHK(r == 1 && st_init == 1 && g_st.obj && !strncmp(xh, "Init1;Title4;Money777,0;In;", 27));
    CHK(st_step() == 1 && st_upd == 1);
    g_st_mem_patched = 1; /* v75b: Patch IsOpenMemory gilt als gesetzt */
    xh[0] = 0; *(int *)(st_cb + 0x18) = 2; *(int *)(st_cb + 0x14) = 0; /* v75: 1 = Online Profil, 2 = Werkzeuge */
    r = st_step();
    printf("  Punkt 1: Rueckgabe %d, Zustand %d, Filme %d, Kopfzeile %s\n", r, g_ng.state, film_n, xh);
    CHK(r == 1 && !g_st.obj && st_fin == 1 && st_del == 1 && g_st.sel == 2 && g_ng.state == 1 && g_ng.ui && film_n == 1);
    CHK((*(FFilm **)(g_ng.ui + 0x58))->kind == 3 && !strcmp(xh, "Init0;Txt29;In;") && g_msg_scope == 0);

    printf("--- 3. Erst wenn all_ning steht (mind. 2 Bilder): 7 Funktionen, Initialize(false)\n");
    CHK(st_step() == 1 && st_step() == 1 && st_step() == 1 && g_ng.state == 1 && !calls[0] && f_nut.n == 0); /* Film leer */
    film_ready();
    CHK(st_step() == 1 && g_ng.state == 2 && f_nut.n == NG_FN_N && fn_handler == &g_ng_handler);
    static const char *const FN[7] = {"GetWindowStringItem", "GetWindowStringPossNum", "GetItemNum", "GetPaletteItemData",
                                      "UpdataPaletteItemData", "GetItemData", "SetClosed"};
    for (i = 0; i < NG_FN_N; i++) CHK(!strcmp(f_nut.name[i], FN[i]) && f_nut.val[i].v.i == i);
    printf("  Aufrufe: %s\n", calls);
    CHK(!strcmp(calls, "N:Initialize(false);PAD:N:Initialize;") && st_init == 1); /* v78: Steuerkreuz-Bild */
    CHK(st_step() == 1 && st_step() == 1 && g_ng.state == 2 && !g_st.obj);        /* offen: Figur steht, kein Startmenue */

    printf("--- 4. Texte und Anzahl\n");
    gv(&ret, 0); call_fn(0, &ret, NULL, 0); CHK(ret.type == 6 && !strcmp(ret.v.s, "Ninja-Werkzeuge"));
    gv(&ret, 0); call_fn(1, &ret, NULL, 0); CHK(ret.type == 6 && !strcmp(ret.v.s, ""));   /* wie dt. Storm 4: leer */
    gv(&ret, 0); call_fn(2, &ret, NULL, 0); CHK(ret.type == 5 && ret.v.d == 9);

    printf("--- 5. GetPaletteItemData: belegte Plaetze Text/Zahl, leere null\n");
    call_arr(3, 2, 0);
    printf("  oben: %s / %s / x%d / %s, links: Typ %x\n", fstr(&f_pal[0], "itemId"), fstr(&f_pal[0], "itemName"),
           (int)fget(&f_pal[0], "itemNum")->v.i, fstr(&f_pal[0], "itemIconFileName"), fget(&f_pal[2], "itemId")->type);
    CHK(!strcmp(fstr(&f_pal[0], "itemId"), "BATTLE_ITEM81") && !strcmp(fstr(&f_pal[0], "itemName"), "Chakra-Regeneration"));
    CHK(fget(&f_pal[0], "itemNum")->type == 3 && fget(&f_pal[0], "itemNum")->v.i == 2);
    CHK(!strcmp(fstr(&f_pal[0], "itemIconFileName"), "c_bat_153"));
    CHK(!strcmp(fstr(&f_pal[1], "itemId"), "BATTLE_ITEM93") && fget(&f_pal[1], "itemNum")->v.i == 99);
    for (i = 2; i < 4; i++) {
        CHK(fget(&f_pal[i], "itemId")->type == 1 && fget(&f_pal[i], "itemName")->type == 1);
        CHK(fget(&f_pal[i], "itemIconFileName")->type == 1 && fget(&f_pal[i], "itemNum")->type == 3 && fget(&f_pal[i], "itemNum")->v.i == 0);
    }

    printf("--- 6. GetItemData: min(7, Anzahl) Eintraege ab start, paletteNo = Platz oder -1 (v79)\n");
    for (i = 0; i < NG_DISP + 2; i++) memset(&f_item[i], 0, sizeof f_item[i]);
    call_arr(5, 1, 0);
    printf("  0: %s %s x%d %s Platz %d | 2: %s Platz %d | 6: %s Platz %d\n", fstr(&f_item[0], "itemId"),
           fstr(&f_item[0], "itemName"), (int)fget(&f_item[0], "itemNum")->v.i, fstr(&f_item[0], "itemIconFileName"),
           (int)fget(&f_item[0], "paletteNo")->v.i, fstr(&f_item[2], "itemId"), (int)fget(&f_item[2], "paletteNo")->v.i,
           fstr(&f_item[6], "itemId"), (int)fget(&f_item[6], "paletteNo")->v.i);
    CHK(!strcmp(fstr(&f_item[0], "itemId"), "BATTLE_ITEM76") && !strcmp(fstr(&f_item[0], "itemName"), "Wundsalbe"));
    CHK(fget(&f_item[0], "itemNum")->type == 3 && fget(&f_item[0], "itemNum")->v.i == 3);
    CHK(!strcmp(fstr(&f_item[0], "itemIconFileName"), "c_bat_148") && fget(&f_item[0], "paletteNo")->type == 3);
    CHK(fget(&f_item[0], "paletteNo")->v.i == -1 && !strncmp(fstr(&f_item[0], "itemDescription"), "<color red>Minimal", 18));
    CHK(!strcmp(fstr(&f_item[2], "itemId"), "BATTLE_ITEM81") && fget(&f_item[2], "paletteNo")->v.i == 0);
    CHK(!strcmp(fstr(&f_item[6], "itemId"), "BATTLE_ITEM93") && fget(&f_item[6], "paletteNo")->v.i == 1);
    CHK(f_item[7].n == 0 && f_item[8].n == 0);                                       /* nur 7 Zeilen */
    for (i = 0; i < NG_DISP + 2; i++) memset(&f_item[i], 0, sizeof f_item[i]);
    call_arr(5, 1, 2);                                                               /* gescrollt: ab dem 3. Item */
    CHK(!strcmp(fstr(&f_item[0], "itemId"), "BATTLE_ITEM81") && !strcmp(fstr(&f_item[6], "itemId"), "BATTLE_ITEM150"));
    CHK(fget(&f_item[6], "itemNum")->v.i == 7 && fget(&f_item[4], "paletteNo")->v.i == 1);
    for (i = 0; i < NG_DISP + 2; i++) memset(&f_item[i], 0, sizeof f_item[i]);
    call_arr(5, 1, 5);                                                               /* hinter dem Ende: leer, kein Absturz */
    CHK(!strcmp(fstr(&f_item[3], "itemId"), "BATTLE_ITEM150") && !strcmp(fstr(&f_item[4], "itemId"), ""));
    CHK(fget(&f_item[4], "itemIconFileName")->type == 1 && fget(&f_item[4], "paletteNo")->v.i == -1);

    printf("--- 7. UpdataPaletteItemData: Plaetze uebernehmen, pruefen, speichern\n");
    /* Flash hat getauscht: oben <- Nahrungspillen (verwaltete Zeichenkette), unten <- Chakra-Regeneration,
       links <- nicht besessenes Item, rechts <- doppelt (Nahrungspillen) */
    static const char *managed = "BATTLE_ITEM90";
    { GfxVal v; gv(&v, 0x46); v.v.s = (const char *)&managed; int k = fobj_slot(&f_pal[0], "itemId"); f_pal[0].val[k] = v; }
    set_str(&f_pal[1], "itemId", "BATTLE_ITEM81");
    set_str(&f_pal[2], "itemId", "BATTLE_ITEM78");
    set_str(&f_pal[3], "itemId", "BATTLE_ITEM90");
    int s0 = g_ng.saves;
    call_arr(4, 2, 0);
    printf("  Palette: %d %d %d %d (gespeichert %d)\n", g_pal[0], g_pal[1], g_pal[2], g_pal[3], g_ng.saves - s0);
    CHK(g_pal[0] == b90 && g_pal[1] == b81 && g_pal[2] == -1 && g_pal[3] == -1 && g_ng.saves == s0 + 1);
    CHK(count_lines_in("ninjaheroes_save.txt", "palette.0=BATTLE_ITEM90\n") == 1);
    CHK(count_lines_in("ninjaheroes_save.txt", "palette.1=BATTLE_ITEM81\n") == 1 && count_prefix("ninjaheroes_save.txt", "palette.") == 2);
    call_arr(4, 2, 0); CHK(g_ng.saves == s0 + 1);                                     /* unveraendert: nicht neu schreiben */
    set_str(&f_pal[2], "itemId", "BATTLE_ITEM150"); set_null(&f_pal[1], "itemId"); set_str(&f_pal[3], "itemId", "");
    call_arr(4, 2, 0);
    CHK(g_pal[0] == b90 && g_pal[1] == -1 && g_pal[2] == b150 && g_pal[3] == -1 && g_ng.saves == s0 + 2);
    for (i = 0; i < NG_DISP + 2; i++) memset(&f_item[i], 0, sizeof f_item[i]);
    call_arr(5, 1, 0);                                                               /* Flash fragt danach neu: Markierungen */
    CHK(fget(&f_item[5], "paletteNo")->v.i == 0 && fget(&f_item[2], "paletteNo")->v.i == -1);
    g_inv_loaded = 0; inv_load(); CHK(g_pal[0] == b90 && g_pal[1] == -1 && g_pal[2] == b150 && g_pal[3] == -1);
    CHK(b76 >= 0 && b77 >= 0 && b84 >= 0 && b144 >= 0);

    printf("--- 8. SetClosed(false) nichts, SetClosed(true) -> zu, zurueck ins Startmenue (Hauptmenue-Kopfzeile)\n");
    { GfxVal a; gv_bool(&a, 0); call_fn(6, NULL, &a, 1); }
    CHK(st_step() == 1 && g_ng.state == 2);
    { GfxVal a; gv_bool(&a, 1); call_fn(6, NULL, &a, 1); }
    xh[0] = 0; int d0 = ui_dtor_n;
    r = st_step();
    printf("  nach SetClosed: Rueckgabe %d, Startmenue %p, Kopfzeile %s\n", r, (void *)g_st.obj, xh);
    CHK(r == 1 && g_ng.state == 0 && !g_ng.ui && unload_ng == 1 && ui_dtor_n == d0 + 1);
    CHK(st_init == 2 && g_st.obj && g_st.reopen == 0 && !strcmp(xh, "Init1;Title4;Money777,0;In;") && g_msg_scope == NH_MSG_START);

    printf("--- 9. Datei nicht geladen / Film kommt nie / Aufraeumen\n");
    *(int *)(st_cb + 0x18) = 2; f_loaded_val = 0; /* v75: 2 = Werkzeuge */
    r = st_step();
    CHK(r == 0 && !g_st.obj && g_ng.state == 0 && film_n == 1);                      /* Menue zu, nichts angelegt */
    f_loaded_val = 1;
    CHK(ng_open() == 1 && g_ng.state == 1 && film_n == 2);
    for (i = 0; i < 299; i++) CHK(ng_step() == 1);
    CHK(ng_step() == 0 && g_ng.state == 0 && unload_ng == 2);                        /* f_pool[1] nie bereit */
    CHK(ng_open() == 1); ng_free(); CHK(g_ng.state == 0 && !g_ng.ui && unload_ng == 3);
    ng_free(); CHK(unload_ng == 3);                                                  /* doppelt frei: nichts */
    nh_reset_progress();                                                             /* Neues Spiel: Palette leer */
    CHK(g_pal[0] == -1 && g_pal[2] == -1 && !g_inv_loaded);
    remove("ninjaheroes_save_alt.txt");

    printf(ok ? "ALLE TESTS OK\n" : "FEHLER\n");
    return !ok;
}
