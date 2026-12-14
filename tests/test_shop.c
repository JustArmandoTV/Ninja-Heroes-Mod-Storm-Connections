/* Offline-Test DLL v51: Kaufen im Bandai-Warenhaus - Ansprechen (A), Sprechfenster (Stand-Demo-Befehle),
   Storm-4-Ladenmenue shop_cm4 + Kaufliste shop_lis4 (nachgebautes Scaleform-Objekt-Interface), Ja/Nein, Ryo/Items,
   Speicherdatei, Aufraeumen. Bauen (im Ordner ninja_heroes):
     x86_64-w64-mingw32-gcc -O2 -Wall -Wextra -Idll -o tests/test_shop.exe tests/test_shop.c -lm
   Starten im Ordner tests: ./test_shop.exe -> "ALLE TESTS OK" */
#define DllMain DllMain_unused
#include "C:/Users/DEIN_NAME/Desktop/NSUNS4 Engine/ninja_heroes/dll/ninjaheroes.c"
#undef DllMain
#include <stdlib.h>

static void put_jmp(uint8_t *at, void *fn) { at[0]=0x48; at[1]=0xb8; memcpy(at+2,&fn,8); at[10]=0xff; at[11]=0xe0; }
static int ok = 1;
#define CHK(c) do { if (!(c)) { printf("  Bedingung falsch (Zeile %d): %s\n", __LINE__, #c); ok = 0; } } while (0)

/* ---- nachgebautes Scaleform-Objekt: bis zu 32 Member (Name -> Wert) ---- */
typedef struct { char name[32][40]; GfxVal val[32]; char str[32][256]; int n; } FObj;
static FObj f_cmn, f_list, f_elem[SH_DISP];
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
static char f_elemget(void *iface, void *data, unsigned i, GfxVal *out) {
    (void)iface; (void)data;
    if (i >= SH_DISP) return 0;
    gv(out, 8); out->iface = &f_iface; out->v.i = (int64_t)(intptr_t)&f_elem[i];
    return 1;
}
static void f_rel(void *iface, GfxVal *v, void *d) { (void)iface; (void)v; (void)d; }
/* v53: SetElement (vt[13]) - GetFileName-Feld (Daten 1) */
static char f_files[40][96]; static int f_files_n;
static char f_elemset(void *iface, void *data, unsigned i, GfxVal *v) {
    (void)iface;
    if ((intptr_t)data != 1 || i >= 40 || (v->type & 0x8f) != 6) return 0;
    snprintf(f_files[i], sizeof f_files[i], "%s", v->v.s);
    if ((int)i + 1 > f_files_n) f_files_n = (int)i + 1;
    return 1;
}
static const GfxVal *fget(FObj *o, const char *name) {
    for (int i = 0; i < o->n; i++) if (!strcmp(o->name[i], name)) return &o->val[i];
    static GfxVal none; gv(&none, 0); return &none;
}
/* ---- Filme: je UI ein eigenes Film-Verzeichnis (Kopf + 1 Knoten), Film = Eintrag im Pool ---- */
typedef struct { uint8_t head[0x40], node[0x40]; int kind, ready; } FFilm; /* kind 1 shop_cm4, 2 shop_lis4 */
static FFilm f_pool[16]; static int f_pool_n;
static int ui_ctor_n, ui_dtor_n, film_n, unload_cmn, unload_list;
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
    if (a == 1 && b == 4 && c == 0) F->kind = !strcmp(p, SH_CMN_PATH) ? 1 : !strcmp(p, SH_LIST_PATH) ? 2 : 0;
    film_n++; *h = NULL; return NULL;
}
static void f_rel_h(void *h) { (void)h; }
static int f_loaded_val = 1;
static int f_loaded(void *l, const char *p) { (void)l; (void)p; return f_loaded_val; }
static void f_unload(void *ui, const char *p) { (void)ui; unload_cmn += !strcmp(p, SH_CMN_PATH); unload_list += !strcmp(p, SH_LIST_PATH); }
static void f_getobj(FFilm *F, GfxVal *out, const char *path) {
    gv(out, 0);
    if (!F->ready) return;
    if (!strcmp(path, "_root.all_nut") && F->kind) {
        gv(out, 8); out->iface = &f_iface; out->v.i = (int64_t)(intptr_t)(F->kind == 1 ? &f_cmn : &f_list);
    }
    if ((F->kind == 1 && !strcmp(path, "_root.all_nut.all_top")) || (F->kind == 2 && !strcmp(path, "_root.all_nut.all_list"))) {
        gv(out, 10); out->iface = &f_iface; out->v.i = 1;
    }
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
static char calls[4096]; /* "C:Fn;" Menue, "L:Fn;" Kaufliste */
static void f_invoke(void *ui, const char *path, const char *obj, const char *fn, void *res, GfxVal *args, int n) {
    (void)ui; (void)res; (void)args;
    char b[96];
    snprintf(b, sizeof b, "%s:%s%s;", !strcmp(path, SH_CMN_PATH) ? "C" : !strcmp(path, SH_LIST_PATH) ? "L" : "?", fn,
             n ? "(..)" : "");
    if (strcmp(obj, "_root.all_nut")) strcat(calls, "OBJ?");
    if (strlen(calls) + strlen(b) < sizeof calls) strcat(calls, b);
}
static int top_vis = 1, top_set_n; /* v82: Menueleiste all_top */
static void f_uiset(void *ui, const char *path, const char *obj, const char *name, GfxVal *v) {
    (void)ui;
    if (!strcmp(path, SH_CMN_PATH) && !strcmp(obj, "_root.all_nut.all_top") && !strcmp(name, "visible")) {
        top_vis = (v->v.i & 0xff) ? 1 : 0; top_set_n++; }
}
/* ---- Sprechfenster (Stand-Demo-Befehle) ---- */
static int cap_frame_n, cap_show_n, cap_close_n, cap_del_n, cap_type = -1, cap_a = -1, cap_b = -1, cap_delay = -1;
static char cap_key[64], cap_cast[16], cap_mode[16], cap_show_key[64];
static uint8_t fake_mgr[0x200], fake_win[0x200]; static int win_closed, fx_on = 1;
static void f_cap_frame(const char *k, const char *c, const char *m, int a, int b, int t) {
    cap_frame_n++; snprintf(cap_key, sizeof cap_key, "%s", k); snprintf(cap_cast, sizeof cap_cast, "%s", c);
    snprintf(cap_mode, sizeof cap_mode, "%s", m); cap_a = a; cap_b = b; cap_type = t; }
static void f_cap_show(const char *k, int d) { cap_show_n++; snprintf(cap_show_key, sizeof cap_show_key, "%s", k); cap_delay = d; }
static void f_cap_close(void) { cap_close_n++; }
static void f_cap_del(void) { cap_del_n++; }
static char f_win_closed(void *w) { return w == fake_win && win_closed; }
static void *f_mgr(void) { return fake_mgr; }
static char f_fx_on(void) { return (char)fx_on; }
/* ---- Ja/Nein-Fenster ---- */
static int dlg_open_n, dlg_close_n, dlg_dtor_n; static char dlg_msg[32]; static uint8_t *dlg_last;
static void f_dlg_dtor(void *d, int fl) { (void)d; (void)fl; dlg_dtor_n++; }
static void *f_dlg_vt[4] = {(void *)f_dlg_dtor};
static void f_dlg_ctor(uint8_t *d, const char *n, int z) { (void)n; (void)z; *(void **)d = f_dlg_vt; dlg_last = d; }
static void f_dlg_msg(void *d, const char *m, int z) { (void)d; (void)z; snprintf(dlg_msg, sizeof dlg_msg, "%s", m); }
static void f_dlg_nop(void *d) { (void)d; }
static void f_dlg_nop2(void *d, int a) { (void)d; (void)a; }
static void f_dlg_open(void *d) { (void)d; dlg_open_n++; }
static void f_dlg_close(void *d) { (void)d; dlg_close_n++; }
/* ---- Kopfzeile, Figur, Controller ---- */
static char xh[1024];
static void f_xh_init(void *o, int n) { (void)o; char b[32]; sprintf(b, "Init%d;", n); strcat(xh, b); }
static void f_xh_title(void *o, int n) { (void)o; char b[32]; sprintf(b, "Title%d;", n); strcat(xh, b); }
static void f_xh_money(void *o, int m, int d) { (void)o; char b[48]; sprintf(b, "Money%d,%d;", m, d); strcat(xh, b); }
static void f_xh_kp(void *o, int m, int d) { (void)o; (void)m; (void)d; } /* v68 SetBP/SetRank: nicht mitprotokolliert */
static void f_xh_in(void *o) { (void)o; strcat(xh, "In;"); }
static void f_xh_out(void *o) { (void)o; strcat(xh, "Out;"); }
static int dir_n, anim_n; static float dir_rz = -999.0f;
static void f_dircast(const char *n, float rx, float ry, float rz, int a, int b) { (void)n; (void)rx; (void)ry; (void)a; (void)b; dir_n++; dir_rz = rz; }
static void f_motion(const char *n, const char *f, const char *a, int64_t i) { (void)n; (void)f; (void)a; (void)i; anim_n++; }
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
static void call_bool(int idx, int b) { GfxVal a; gv_bool(&a, b); call_fn(idx, NULL, &a, 1); }
static void call_num2(int idx, double x, double y) { GfxVal a[2]; gv_num(&a[0], x); gv_num(&a[1], y); call_fn(idx, NULL, a, 2); }
static void film_ready(void) { for (int i = 0; i < 16; i++) f_pool[i].ready = 1; }
static void press(void) { pad_btn = 0x1000; }
static void release(void) { pad_btn = 0; }

static int count_lines_in(const char *file, const char *needle) {
    FILE *f = fopen(file, "r"); char line[256]; int n = 0;
    if (!f) return 0;
    while (fgets(line, sizeof line, f)) if (!strcmp(line, needle)) n++;
    fclose(f); return n;
}
static void fill_items(void) { /* GetItemData(0, m_ItemInfo) */
    memset(f_elem, 0, sizeof f_elem);
    GfxVal a[2]; gv_num(&a[0], 0); gv(&a[1], 9); a[1].iface = &f_iface; a[1].v.i = 1;
    call_fn(SH_LIST_BASE + 9, NULL, a, 2);
}

int main(void) {
    g_log = stdout;
    remove("ninjaheroes_save.txt");
    FILE *sf = fopen("ninjaheroes_save.txt", "w");
    fprintf(sf, "# test\ngewaehlt=46\nstartpaket=1\nryo=10000\nitem.BATTLE_ITEM93=98\nitem.BATTLE_ITEM76=3\n"); fclose(sf);
    uint8_t *mem = VirtualAlloc(NULL, 0x23400000, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE);
    if (!mem) return 1;
    g_base = mem;
    put_jmp(mem + 0x127c020, (void *)f_hash); put_jmp(mem + 0xea5d40, (void *)f_getobj); put_jmp(mem + 0xea5d00, (void *)f_mkfn);
    put_jmp(mem + 0x106500, (void *)f_gvfree); put_jmp(mem + 0x10d7c0, (void *)f_num); put_jmp(mem + 0x1a6780, (void *)f_str);
    put_jmp(mem + RVA_GAME_ALLOC, (void *)f_alloc); put_jmp(mem + 0x72b060, (void *)f_uictor); put_jmp(mem + 0x72b870, (void *)f_mkfilm);
    put_jmp(mem + 0xea5e70, (void *)f_rel_h); put_jmp(mem + 0xc0f9a0, (void *)f_loaded); put_jmp(mem + 0x72c5d0, (void *)f_invoke); put_jmp(mem + RVA_UI_SET, (void *)f_uiset);
    put_jmp(mem + 0x72bb50, (void *)f_unload);
    put_jmp(mem + RVA_CAP_FRAME, (void *)f_cap_frame); put_jmp(mem + RVA_CAP_SHOW, (void *)f_cap_show);
    put_jmp(mem + RVA_CAP_CLOSE, (void *)f_cap_close); put_jmp(mem + RVA_CAP_DELETE, (void *)f_cap_del);
    put_jmp(mem + RVA_WIN_CLOSED, (void *)f_win_closed); put_jmp(mem + RVA_FX_MGR, (void *)f_mgr); put_jmp(mem + RVA_FX_ON, (void *)f_fx_on);
    *(uint8_t **)(fake_mgr + 0xb8) = fake_win;
    put_jmp(mem + RVA_DLG_CTOR, (void *)f_dlg_ctor); put_jmp(mem + RVA_DLG_SET_MSG, (void *)f_dlg_msg);
    put_jmp(mem + RVA_DLG_812CD0, (void *)f_dlg_nop2); put_jmp(mem + RVA_DLG_8114D0, (void *)f_dlg_nop);
    put_jmp(mem + RVA_DLG_810D90, (void *)f_dlg_nop2); put_jmp(mem + RVA_DLG_8118A0, (void *)f_dlg_nop);
    put_jmp(mem + RVA_DLG_OPEN, (void *)f_dlg_open); put_jmp(mem + RVA_DLG_CLOSE, (void *)f_dlg_close);
    put_jmp(mem + RVA_XH_INIT, (void *)f_xh_init); put_jmp(mem + RVA_XH_TITLE, (void *)f_xh_title);
    put_jmp(mem + RVA_XH_MONEY, (void *)f_xh_money); put_jmp(mem + RVA_XH_BP, (void *)f_xh_kp); put_jmp(mem + RVA_XH_RANK, (void *)f_xh_kp); put_jmp(mem + RVA_XH_IN, (void *)f_xh_in); put_jmp(mem + RVA_XH_OUT, (void *)f_xh_out);
    put_jmp(mem + 0x5b9e10, (void *)f_dircast); put_jmp(mem + 0x5bc070, (void *)f_motion);
    f_iface_vt[4] = (void *)f_get; f_iface_vt[2] = (void *)f_rel; f_iface_vt[5] = (void *)f_set; f_iface_vt[12] = (void *)f_elemget; f_iface_vt[13] = (void *)f_elemset;
    static uint8_t fake_hdr[0x98];
    g_mm_nocheck = 1; g_mm.ok = 1; g_mm.loader = (void *)1;
    g_fx.checked = 1; g_fx.ok = 1; g_fx.hdr = fake_hdr;
    p_get_state = f_xinput;
    nh_msg_init();
    g_area = AREA_SHOP; g_fl.inited = 1; g_fl.active = 1;
    g_fl.x = -235.0f; g_fl.y = -428.0f; g_fl.yaw = 170.0f;
    int i, r;

    printf("--- 1. Texte (Sprechfenster mit Sprechername, Storm-4-Texte)\n");
    CHK(nh_msg_find("town_shop_0002", 0) == NULL);                                 /* ausserhalb des Ladens: nativ */
    nh_msg_scope(NH_MSG_SHOP);
    {
        NhMsgEntry *e = nh_msg_find("town_shop_0002", 0), *b = nh_msg_find(NULL, nh_key_crc("town_shop_0003"));
        NhMsgEntry *s = nh_msg_find(NH_SPK_SHOP, 0), *pp = nh_msg_find("MSG_PrevPage", 0);
        CHK(e && !strcmp(e->b, "Willkommen!") && !strcmp(e->a, "Kramladen-Mitarbeiter") && !strcmp(e->spk, NH_SPK_SHOP));
        CHK(e && e->r0 == nh_key_crc("town_shop_0002") && e->r4 == 0xFFFFFFFF00000000ull && e->r5 == 0xFFFF && !e->r6);
        CHK(b && !strcmp(b->b, "Danke, und komm bald wieder!") && b->spk == e->spk);
        CHK(s && !strcmp(s->b, "Kramladen-Mitarbeiter") && !s->spk && !s->r4);    /* Name kommt als Text des Sprechers */
        CHK(pp && !strcmp(pp->b, "Vorige"));
        CHK(nh_msg_find("eventcheck_000", 0) == NULL && nh_msg_find("shop_006", 0) == NULL); /* shop_006: nativ */
        nh_msg_scope(NH_MSG_START);
        NhMsgEntry *m = nh_msg_find("eventcheck_000", 0);
        CHK(m && !m->spk && !strcmp(m->a, "") && !m->r4 && !m->r5);                 /* Menue-Eintraege unveraendert */
        CHK(nh_msg_find("town_shop_0002", 0) == NULL);
    }
    nh_msg_scope(0);
    for (i = 0; i < SH_N; i++) CHK(sh_item(i) >= 0 && NH_ITEMS[sh_item(i)].tab == 0);
    CHK(NH_ITEMS[sh_item(0)].buy == 2000 && NH_ITEMS[sh_item(1)].buy == 6000 && NH_ITEMS[sh_item(2)].buy == 4000);
    CHK(NH_ITEMS[sh_item(3)].buy == 1500 && NH_ITEMS[sh_item(4)].buy == 1000 && NH_ITEMS[sh_item(5)].buy == 1000);
    CHK(NH_ITEMS[sh_item(6)].buy == 1000 && SH_CMN_N == 17 && SH_LIST_N == 21);

    printf("--- 2. Ansprechen nur nah, zugewandt, ohne Menue, mit neuem A\n");
    CHK(sh_step() == 0 && g_sh.state == SH_IDLE);
    g_fl.x = 200.0f; press(); CHK(sh_step() == 0); release(); sh_step();           /* zu weit weg */
    g_fl.x = -235.0f; g_fl.yaw = 0.0f; press(); CHK(sh_step() == 0); release(); sh_step(); /* schaut weg */
    g_fl.yaw = 170.0f; g_st.obj = (uint8_t *)1; press(); CHK(sh_step() == 0); release(); sh_step(); g_st.obj = NULL;
    press(); g_area = AREA_KONOHA; CHK(sh_step() == 0); release(); g_area = AREA_SHOP; sh_step(); /* nur im Laden */
    press(); g_fl.active = 0; CHK(sh_step() == 0); release(); sh_step(); g_fl.active = 1; /* Einblenden */
    CHK(cap_frame_n == 0 && g_sh.state == SH_IDLE && !g_inv_loaded);
    press(); sh_step(); CHK(sh_step() == 0 || g_sh.state == SH_HELLO);              /* gehalten: kein zweites Ansprechen */
    release(); sh_free(); cap_frame_n = cap_show_n = cap_close_n = cap_del_n = 0; g_fl.yaw = 170.0f;
    sh_step(); press(); r = sh_step();
    printf("  angesprochen: Rueckgabe %d, Zustand %d, Sprechfenster '%s' (%s, %s, %d/%d/%d), Blick %.1f, %d Ryo\n", r,
           g_sh.state, cap_key, cap_cast, cap_mode, cap_a, cap_b, cap_type, dir_rz, g_ryo);
    CHK(r == 1 && g_sh.state == SH_HELLO && cap_frame_n == 1 && !strcmp(cap_key, SH_MSG_HELLO) && !strcmp(cap_cast, ""));
    CHK(!strcmp(cap_mode, "auto") && cap_a == 0 && cap_b == 0 && cap_type == 9);
    CHK(cap_show_n == 1 && !strcmp(cap_show_key, SH_MSG_HELLO) && cap_delay == 0);
    CHK(fabsf(dir_rz - 180.0f) < 0.01f && fabsf(fabsf(g_fl.yaw) - 180.0f) < 0.01f && g_msg_scope == NH_MSG_SHOP);
    CHK(g_inv_loaded && g_ryo == 10000 && g_inv[inv_find("BATTLE_ITEM93")] == 98);

    printf("--- 3. Sprechfenster: A erst nach %d Bildern, Schliessen abwarten, dann Ladenmenue\n", SH_CAP_MIN);
    for (i = 0; i < 30; i++) CHK(sh_step() == 1);                                   /* A gehalten: nichts */
    CHK(cap_close_n == 0);
    release(); sh_step(); press(); r = sh_step();
    CHK(r == 1 && cap_close_n == 1 && g_sh.cap == 2 && cap_del_n == 0);
    release();
    for (i = 0; i < 5; i++) CHK(sh_step() == 1);                                    /* Fenster blendet aus */
    CHK(cap_del_n == 0 && !g_sh.cmn);
    win_closed = 1; r = sh_step();
    CHK(r == 2 && cap_del_n == 1 && g_sh.cap == 0 && g_sh.state == SH_CMN_LOAD && g_sh.cmn && film_n == 1);
    CHK((*(FFilm **)(g_sh.cmn + 0x58))->kind == 1);

    printf("--- 4. Ladenmenue shop_cm4: erst wenn all_top steht, 17 Funktionen, Initialize, Kopfzeile Bandai\n");
    CHK(sh_step() == 2 && sh_step() == 2 && g_sh.state == SH_CMN_LOAD);             /* Film noch leer */
    film_ready();
    CHK(sh_step() == 2 && g_sh.state == SH_CMN && f_cmn.n == SH_CMN_N && fn_handler == &g_sh_handler);
    for (i = 0; i < SH_CMN_N; i++) CHK(!strcmp(f_cmn.name[i], SH_CMN_FN[i]) && f_cmn.val[i].v.i == i);
    printf("  Aufrufe: %s | Kopfzeile: %s\n", calls, xh);
    CHK(!strcmp(calls, "C:Initialize;") && !strcmp(xh, "Init1;Title6;Money10000,0;In;"));
    GfxVal ret;
    gv(&ret, 0); call_fn(0, &ret, NULL, 0); CHK(ret.type == 5 && ret.v.d == 17);    /* GetShopType = BANDAI */
    gv(&ret, 0); call_fn(1, &ret, NULL, 0); CHK(ret.type == 5 && ret.v.d == 0);     /* nur Kaufen */
    gv(&ret, 0); call_fn(2, &ret, NULL, 0); CHK(ret.type == 5 && ret.v.d == 0);
    gv(&ret, 0); call_fn(4, &ret, NULL, 0); CHK(ret.type == 5 && ret.v.d == 1);
    gv(&ret, 0); call_fn(5, &ret, NULL, 0); CHK(ret.type == 6 && !strcmp(ret.v.s, "Kaufen"));
    gv(&ret, 0); call_fn(12, &ret, NULL, 0); CHK(ret.type == 6 && !strcmp(ret.v.s, ""));
    calls[0] = 0;
    call_bool(14, 1); CHK(sh_step() == 2 && !strcmp(calls, "C:EnablePad;C:SetUpKeyHelp;C:ResetUpScrollHelp;"));
    call_bool(14, 0); calls[0] = 0; CHK(sh_step() == 2 && !calls[0]);              /* SetOpened(false): nichts */

    printf("--- 5. Kaufen gewaehlt -> Kaufliste shop_lis4 (Typ 17, 21 Funktionen, Index 100+)\n");
    { GfxVal a; gv_num(&a, 0); call_fn(3, NULL, &a, 1); }                         /* SetTradeMode(0) */
    call_bool(16, 1); calls[0] = 0;
    CHK(sh_step() == 2 && !strcmp(calls, "C:DisablePad;") && g_sh.state == SH_LIST_LOAD && g_sh.list && film_n == 2);
    CHK((*(FFilm **)(g_sh.list + 0x58))->kind == 2);
    film_ready();
    CHK(sh_step() == 2 && sh_step() == 2 && sh_step() == 2 && g_sh.state == SH_LIST && f_list.n == SH_LIST_N);
    for (i = 0; i < SH_LIST_N; i++) CHK(!strcmp(f_list.name[i], SH_LIST_FN[i]) && f_list.val[i].v.i == SH_LIST_BASE + i);
    CHK(!strcmp(calls, "C:DisablePad;L:Initialize;"));
    gv(&ret, 0); call_fn(SH_LIST_BASE + 0, &ret, NULL, 0); CHK(ret.v.d == 17);
    gv(&ret, 0); call_fn(SH_LIST_BASE + 1, &ret, NULL, 0); CHK(ret.type == 5 && ret.v.d == 0);
    static const char *const W[7] = {"Items", "Preis", "Kauf", "Anzahl", "Gesamtbetrag", "Ryo", "Ausverkauft"};
    for (i = 0; i < 7; i++) { gv(&ret, 0); call_fn(SH_LIST_BASE + 2 + i, &ret, NULL, 0); CHK(ret.type == 6 && !strcmp(ret.v.s, W[i])); }
    gv(&ret, 0); call_fn(SH_LIST_BASE + 10, &ret, NULL, 0); CHK(ret.v.d == 29 && SH_N == 29); /* GetItemNum (v62) */
    gv(&ret, 0); call_fn(SH_LIST_BASE + 11, &ret, NULL, 0); CHK(ret.v.d == 10000);  /* GetTotalMoney */
    f_files_n = 0;
    { GfxVal a; gv(&a, 9); a.iface = &f_iface; a.v.i = 1; call_fn(SH_LIST_BASE + 18, NULL, &a, 1); } /* GetFileName */
    printf("  v53 GetFileName: %d Dateien, erste %s, letzte %s\n", f_files_n, f_files[0], f_files[6]);
    CHK(f_files_n == SH_N && !strcmp(f_files[0], "duel_item/c_bat_153.xfbin") && !strcmp(f_files[4], "duel_item/c_bat_165.xfbin"));
    CHK(!strcmp(f_files[6], "duel_item/c_bat_611.xfbin") && !strcmp(f_files[7], "duel_item/c_bat_148.xfbin"));
    CHK(!strcmp(f_files[SH_N - 1], "duel_item/c_bat_219.xfbin"));
    for (i = 0; i < SH_N; i++) CHK(NH_ITEMS[sh_item(i)].buy > 0);                     /* v62: alle mit Preis */
    fill_items();
    CHK(fget(&f_elem[0], "itemIconLabel")->type == 6 && !strcmp(fget(&f_elem[0], "itemIconLabel")->v.s, f_files[0]));
    CHK(!strcmp(fget(&f_elem[6], "itemIconLabel")->v.s, f_files[6]) && fget(&f_elem[6], "itemIcon")->v.i == 1);
    printf("  Eintrag 0: %s / %s / %d Ryo / Kat. %d / x%d, Eintrag 4: %s x%d\n", fget(&f_elem[0], "itemName")->v.s,
           fget(&f_elem[0], "itemDescription")->v.s, (int)fget(&f_elem[0], "itemMoney")->v.i,
           (int)fget(&f_elem[0], "category")->v.i, (int)fget(&f_elem[0], "itemNum")->v.i, fget(&f_elem[4], "itemName")->v.s,
           (int)fget(&f_elem[4], "itemNum")->v.i);
    CHK(!strcmp(fget(&f_elem[0], "itemName")->v.s, "Chakra-Regeneration") && fget(&f_elem[0], "category")->type == 3);
    CHK(fget(&f_elem[0], "category")->v.i == 5 && fget(&f_elem[0], "itemMoney")->v.i == 2000);
    CHK(fget(&f_elem[0], "itemNum")->v.i == 0 && fget(&f_elem[0], "itemBuyNum")->v.i == 0 && fget(&f_elem[0], "isBuySell")->v.i == 1);
    CHK(fget(&f_elem[0], "isNew")->type == 2 && fget(&f_elem[0], "isNew")->v.i == 0 && fget(&f_elem[0], "itemIcon")->v.i == 1);
    CHK(!strncmp(fget(&f_elem[0], "itemDescription")->v.s, "<color red>Ein wenig Chakra", 27));
    CHK(!strcmp(fget(&f_elem[4], "itemName")->v.s, "Schildkr\xc3\xb6tenpillen") && fget(&f_elem[4], "itemNum")->v.i == 98);
    CHK(!strcmp(fget(&f_elem[6], "itemName")->v.s, "Abwehrbrecher-Angriff") && fget(&f_elem[6], "itemMoney")->v.i == 1000);
    calls[0] = 0;
    call_bool(SH_LIST_BASE + 13, 1); CHK(sh_step() == 2 && !strcmp(calls, "L:EnablePad;L:SetUpKeyHelp;"));

    printf("--- 6. Menge waehlen, OK -> Ja/Nein shop_006; Nein = nichts gekauft\n");
    call_num2(SH_LIST_BASE + 17, 0, 2); call_num2(SH_LIST_BASE + 17, 4, 1); call_num2(SH_LIST_BASE + 17, 99, 5);
    CHK(g_sh.cart[0] == 2 && g_sh.cart[4] == 1 && sh_total() == 5000);
    fill_items(); CHK(fget(&f_elem[0], "itemBuyNum")->v.i == 2);
    { GfxVal a; gv_num(&a, 1); call_fn(SH_LIST_BASE + 16, NULL, &a, 1); }
    calls[0] = 0;
    CHK(sh_step() == 2 && g_sh.state == SH_CONFIRM && dlg_open_n == 1 && !strcmp(dlg_msg, SH_MSG_CONFIRM) && !calls[0]);
    CHK(sh_step() == 2 && g_sh.state == SH_CONFIRM);                                /* Fenster offen */
    *(int32_t *)(dlg_last + 0x1d4) = 3; *(int32_t *)(dlg_last + 0x1d0) = 1;         /* Nein */
    CHK(sh_step() == 2 && g_sh.state == SH_LIST && dlg_close_n == 1 && dlg_dtor_n == 1 && !g_sh.dlg);
    CHK(g_ryo == 10000 && g_sh.cart[0] == 2 && !strcmp(calls, "L:EnablePad;L:SetUpKeyHelp;"));

    printf("--- 7. Ja = kaufen: Ryo ab, Items dazu (max. 99), Speicherdatei, Kopfzeile, Liste neu\n");
    { GfxVal a; gv_num(&a, 1); call_fn(SH_LIST_BASE + 16, NULL, &a, 1); }
    CHK(sh_step() == 2 && g_sh.state == SH_CONFIRM && dlg_open_n == 2);
    *(int32_t *)(dlg_last + 0x1d4) = 3; *(int32_t *)(dlg_last + 0x1d0) = 0;         /* Ja */
    calls[0] = 0; xh[0] = 0;
    CHK(sh_step() == 2 && g_sh.state == SH_LIST && dlg_close_n == 2);
    printf("  nach dem Kauf: %d Ryo, Chakra-Regeneration x%d, Schildkroetenpillen x%d | %s | %s\n", g_ryo,
           g_inv[sh_item(0)], g_inv[sh_item(4)], calls, xh);
    CHK(g_ryo == 5000 && g_inv[sh_item(0)] == 2 && g_inv[sh_item(4)] == 99 && sh_total() == 0);
    CHK(!strcmp(calls, "L:ResetTradeMoney;L:UpdateMoney;L:UpdateItem;L:EnablePad;L:SetUpKeyHelp;"));
    CHK(!strcmp(xh, "Money5000,0;"));
    CHK(count_lines_in("ninjaheroes_save.txt", "ryo=5000\n") == 1 && count_lines_in("ninjaheroes_save.txt", "item.BATTLE_ITEM81=2\n") == 1);
    CHK(count_lines_in("ninjaheroes_save.txt", "item.BATTLE_ITEM93=99\n") == 1 && count_lines_in("ninjaheroes_save.txt", "gewaehlt=46\n") == 1);
    CHK(count_lines_in("ninjaheroes_save.txt", "item.BATTLE_ITEM76=3\n") == 1);
    gv(&ret, 0); call_fn(SH_LIST_BASE + 11, &ret, NULL, 0); CHK(ret.v.d == 5000);   /* UpdateMoney liest neu */
    fill_items(); CHK(fget(&f_elem[0], "itemNum")->v.i == 2 && fget(&f_elem[0], "itemBuyNum")->v.i == 0);
    g_inv_loaded = 0; inv_load(); CHK(g_ryo == 5000 && g_inv[sh_item(0)] == 2 && g_inv[sh_item(4)] == 99);

    printf("--- 8. Zu teuer: kein Ja/Nein, Liste wieder bedienbar\n");
    call_num2(SH_LIST_BASE + 17, 1, 1);
    { GfxVal a; gv_num(&a, 1); call_fn(SH_LIST_BASE + 16, NULL, &a, 1); }
    calls[0] = 0;
    CHK(sh_step() == 2 && g_sh.state == SH_LIST && dlg_open_n == 2 && g_ryo == 5000 && !strcmp(calls, "L:EnablePad;L:SetUpKeyHelp;"));

    printf("--- 9. Kaufliste zu -> Menue; Menue zu -> Abschied town_shop_0003 -> frei\n");
    CHK(top_vis == 0 && top_set_n >= 1); /* v82: Menueleiste aus, solange die Liste offen ist */
    int d0 = ui_dtor_n;
    call_bool(SH_LIST_BASE + 12, 1); calls[0] = 0;
    CHK(sh_step() == 2 && g_sh.state == SH_CMN && !g_sh.list && unload_list == 1 && ui_dtor_n == d0 + 1 && g_sh.cart[1] == 0);
    CHK(!strcmp(calls, "C:EnablePad;C:SetUpKeyHelp;C:ResetUpScrollHelp;"));
    CHK(top_vis == 1); /* v82: wieder sichtbar */

    printf("--- 9b. v53: Symbole kommen nicht (kein SetOpened) -> nach %d Bildern zurueck ins Menue, danach ohne Symbole\n",
           SH_SHOW_MAX);
    call_bool(16, 1);
    CHK(sh_step() == 2 && g_sh.state == SH_LIST_LOAD && g_sh.list);
    film_ready();
    CHK(sh_step() == 2 && sh_step() == 2 && sh_step() == 2 && g_sh.state == SH_LIST && !g_sh.list_shown);
    d0 = ui_dtor_n;
    int still = 1;
    for (i = 0; i < SH_SHOW_MAX; i++) still &= sh_step() == 2 && g_sh.state == SH_LIST;
    CHK(still && !g_sh_noicons);
    CHK(top_vis == 0); /* v82 */
    calls[0] = 0;
    CHK(sh_step() == 2 && g_sh.state == SH_CMN && !g_sh.list && g_sh_noicons && ui_dtor_n == d0 + 1);
    CHK(!strcmp(calls, "C:EnablePad;C:SetUpKeyHelp;C:ResetUpScrollHelp;"));
    call_bool(16, 1);
    sh_step(); film_ready(); sh_step(); sh_step(); sh_step();
    CHK(g_sh.state == SH_LIST);
    f_files_n = 0;
    { GfxVal a; gv(&a, 9); a.iface = &f_iface; a.v.i = 1; call_fn(SH_LIST_BASE + 18, NULL, &a, 1); }
    fill_items();
    CHK(f_files_n == 0 && fget(&f_elem[0], "itemIcon")->v.i == 0 && !strcmp(fget(&f_elem[0], "itemIconLabel")->v.s, ""));
    call_bool(SH_LIST_BASE + 13, 1); CHK(sh_step() == 2 && g_sh.list_shown);
    for (i = 0; i < SH_SHOW_MAX + 5; i++) sh_step();
    CHK(g_sh.state == SH_LIST && g_sh.list);                                         /* sichtbar: kein Zeitlimit */
    call_bool(SH_LIST_BASE + 12, 1);
    CHK(sh_step() == 2 && g_sh.state == SH_CMN && !g_sh.list);
    g_sh_noicons = 0;

    d0 = ui_dtor_n - 1;
    call_bool(13, 1); xh[0] = 0; win_closed = 0;
    r = sh_step();
    CHK(r == 1 && g_sh.state == SH_BYE && !g_sh.cmn && unload_cmn == 1 && ui_dtor_n == d0 + 2 && !strcmp(xh, "Out;"));
    CHK(cap_frame_n == 2 && !strcmp(cap_key, SH_MSG_BYE) && cap_show_n == 2 && !strcmp(cap_show_key, SH_MSG_BYE));
    CHK(g_msg_scope == NH_MSG_SHOP);
    for (i = 0; i < SH_CAP_MIN; i++) CHK(sh_step() == 1);
    press(); CHK(sh_step() == 1 && cap_close_n == 2); release();
    win_closed = 1;
    CHK(sh_step() == 0 && cap_del_n == 2 && g_sh.state == SH_IDLE && g_msg_scope == 0);
    CHK(sh_step() == 0);

    printf("--- 10. Aufraeumen beim Gebietswechsel / ohne Sprechfenster\n");
    press(); CHK(sh_step() == 1 && g_sh.state == SH_HELLO); release();
    g_area = AREA_KONOHA;
    CHK(sh_step() == 0 && g_sh.state == SH_IDLE && cap_close_n == 3 && cap_del_n == 3 && g_msg_scope == 0);
    g_area = AREA_SHOP;
    fx_on = 0; d0 = ui_dtor_n;
    press(); r = sh_step(); release();
    CHK(r == 2 && g_sh.state == SH_CMN_LOAD && g_sh.cmn && cap_frame_n == 3);   /* Stand-Demo aus: direkt ins Menue */
    sh_free();
    CHK(!g_sh.cmn && ui_dtor_n == d0 + 1 && g_sh.state == SH_IDLE && cap_close_n == 3 && g_msg_scope == 0);
    fx_on = 1; f_loaded_val = 0;
    press(); r = sh_step(); release();                                               /* Menue-Datei fehlt: Abschied */
    CHK(r == 1 && g_sh.state == SH_HELLO);
    for (i = 0; i < SH_CAP_MIN; i++) sh_step();
    press(); sh_step(); release(); r = sh_step();
    CHK(r == 1 && g_sh.state == SH_BYE && !g_sh.cmn && !strcmp(cap_key, SH_MSG_BYE));
    sh_free(); f_loaded_val = 1;
    CHK(g_sh.state == SH_IDLE && g_msg_scope == 0);

    printf(ok ? "ALLE TESTS OK\n" : "FEHLER\n");
    return !ok;
}
