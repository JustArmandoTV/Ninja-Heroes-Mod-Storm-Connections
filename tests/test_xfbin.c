/* Offline-Test DLL v53: Symbol-Lader im Hub (ScriptLoadXfbin/ScriptUnloadXfbin ohne Hauptmenue-Verwalter).
   Prueft die drei EXE-Stellen (Originalbytes, neue Bytes), fuehrt die gepatchten Bytes wirklich aus (kleiner Rahmen
   um die 12/16 Byte), nachgebaute Spielfunktionen fuer Laden/Entladen/Buchfuehrung/Aufraeumen des Pfadobjekts.
   Bauen (im Ordner ninja_heroes):
     x86_64-w64-mingw32-gcc -O2 -Wall -Wextra -Idll -o tests/test_xfbin.exe tests/test_xfbin.c -lm
   Starten im Ordner tests: ./test_xfbin.exe -> "ALLE TESTS OK" */
#define DllMain DllMain_unused
#include "C:/Users/DEIN_NAME/Desktop/NSUNS4 Engine/ninja_heroes/dll/ninjaheroes.c"
#undef DllMain
#include <stdlib.h>

static void put_jmp(uint8_t *at, void *fn) { at[0]=0x48; at[1]=0xb8; memcpy(at+2,&fn,8); at[10]=0xff; at[11]=0xe0; }
static int ok = 1;
#define CHK(c) do { if (!(c)) { printf("  Bedingung falsch (Zeile %d): %s\n", __LINE__, #c); ok = 0; } } while (0)

/* ---- nachgebaute Spielfunktionen ---- */
static uint8_t f_rm[16], f_mgr[8], f_scene[8], f_owner[8];
static char load_log[2048], unload_log[1024];
static int load_n, unload_n, reg_n, unreg_n, id_n, push_n, free_n, pop_n, scene_busy;
static void *last_mgr, *last_film, *last_po, *last_owner, *freed;
static void f_load(void *mgr, const char *path, int a, int b) {
    last_mgr = mgr; load_n++;
    snprintf(load_log + strlen(load_log), sizeof load_log - strlen(load_log), "%s,%d,%d;", path, a, b);
}
static void f_unload(void *mgr, const char *path, int flag) {
    last_mgr = mgr; unload_n++;
    snprintf(unload_log + strlen(unload_log), sizeof unload_log - strlen(unload_log), "%s,%d;", path, flag);
}
static void f_reg(void *owner, void *film, void *po) { last_owner = owner; last_film = film; last_po = po; reg_n++; }
static void f_unreg(void *owner, void *film, void *po) { last_owner = owner; last_film = film; last_po = po; unreg_n++; }
static int f_scene_on(void *sm, int id) { CHK(sm == f_scene); return id == scene_busy; }
static int f_id(void *o) { last_po = o; id_n++; return 0x77; }
static void f_push(int id) { CHK(id == 0x77); push_n++; }
static void f_free(void *p) { freed = p; free_n++; }
static void f_pop(void) { pop_n++; }
static void reset_log(void) {
    load_log[0] = unload_log[0] = 0;
    load_n = unload_n = reg_n = unreg_n = id_n = push_n = free_n = pop_n = 0;
    last_mgr = last_film = last_po = last_owner = freed = NULL;
}

/* ---- Pfadobjekt (0x38 Byte): +0 vtable, +0x18 Text (<16) bzw. Zeiger, +0x28 Laenge, +0x30 Platz ---- */
typedef struct { uint8_t b[0x38]; char heap[256]; } PathObj;
static void po_make(PathObj *o, const char *s) {
    memset(o, 0, sizeof *o);
    *(void **)o->b = (void *)0x1234;
    size_t n = strlen(s);
    *(uint64_t *)(o->b + 0x28) = n;
    if (n < 16) { memcpy(o->b + 0x18, s, n + 1); *(uint64_t *)(o->b + 0x30) = 0xf; }
    else { strcpy(o->heap, s); *(char **)(o->b + 0x18) = o->heap; *(uint64_t *)(o->b + 0x30) = 0x40 + n; }
}
static int po_cleared(PathObj *o) {
    return *(uint64_t *)(o->b + 0x28) == 0 && *(uint64_t *)(o->b + 0x30) == 0xf && o->b[0x18] == 0 &&
           *(void **)o->b == g_base + RVA_XF_PATHOBJ_VT;
}

/* ---- gepatchte Stelle wirklich ausfuehren: sub rsp,0x28 | <Stelle> | add rsp,0x28 | ret ---- */
static uint8_t *g_run;
static void run_site(uintptr_t rva, size_t len, void *rcx, void *rdx, void *r8, void *r9) {
    uint8_t *p = g_run;
    memcpy(p, "\x48\x83\xec\x28", 4); p += 4;
    memcpy(p, g_base + rva, len); p += len;
    memcpy(p, "\x48\x83\xc4\x28\xc3", 5);
    ((void (*)(void *, void *, void *, void *))g_run)(rcx, rdx, r8, r9);
}
static int xf_count(const char *path) {
    for (int i = 0; i < XF_MAX; i++) if (g_xf[i].n > 0 && !strcmp(g_xf[i].path, path)) return g_xf[i].n;
    return 0;
}
static int xf_files(void) { int n = 0; for (int i = 0; i < XF_MAX; i++) n += g_xf[i].n > 0; return n; }

#define P153 "data/ui/flash/FLASH_PLAT/duel_item/c_bat_153.xfbin"
#define P611 "data/ui/flash/FLASH_PLAT/duel_item/c_bat_611.xfbin"
#define PMTR "data/ui/flash/FLASH_PLAT/icon_item2/mtr_1_1.xfbin"
#define PNUL "data/ui/flash/FLASH_PLAT/duel_item/null.xfbin"

int main(void) {
    uint8_t *mem = VirtualAlloc(NULL, 0x23400000, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE);
    g_run = VirtualAlloc(NULL, 0x1000, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE);
    if (!mem || !g_run) { printf("kein Speicher\n"); return 1; }
    g_base = mem; g_tramp = mem + 0x10000;
    put_jmp(mem + RVA_XF_LOAD, (void *)f_load);
    put_jmp(mem + RVA_XF_UNLOAD, (void *)f_unload);
    put_jmp(mem + RVA_XF_REG, (void *)f_reg);
    put_jmp(mem + RVA_XF_UNREG, (void *)f_unreg);
    put_jmp(mem + RVA_XF_SCENE_ON, (void *)f_scene_on);
    put_jmp(mem + 0x1273770, (void *)f_id);
    put_jmp(mem + 0x1273960, (void *)f_push);
    put_jmp(mem + 0x12732b0, (void *)f_free);
    put_jmp(mem + 0x1273900, (void *)f_pop);
    *(void **)(f_rm + 8) = f_mgr;
    *(void **)(mem + RVA_XF_RESMGR) = f_rm;
    *(void **)(mem + RVA_XF_SCENEMGR) = f_scene;
    *(void **)(mem + RVA_XFBIN_OWNER) = NULL; /* Hub */

    printf("--- 1. EXE-Stellen: falsche Bytes -> nichts gepatcht; richtige -> nop + mov rax,fn + call rax\n");
    memcpy(mem + RVA_XF_LOAD_SITE, ORIG_XF_LOAD_SITE, 16);
    memcpy(mem + RVA_XF_REG_SITE, ORIG_XF_REG_SITE, 12);
    memcpy(mem + RVA_XF_UNREG_SITE, ORIG_XF_UNREG_SITE, 12);
    mem[RVA_XF_UNREG_SITE + 3] ^= 1;
    CHK(patch_xfbin_hub() == 0 && !g_xf_on && !memcmp(mem + RVA_XF_LOAD_SITE, ORIG_XF_LOAD_SITE, 16));
    CHK(!memcmp(mem + RVA_XF_REG_SITE, ORIG_XF_REG_SITE, 12));
    mem[RVA_XF_UNREG_SITE + 3] ^= 1;
    CHK(patch_xfbin_hub() == 1 && g_xf_on);
    {
        void *f1 = (void *)nh_xf_load, *f2 = (void *)nh_xf_reg, *f3 = (void *)nh_xf_unreg;
        uint8_t *a = mem + RVA_XF_LOAD_SITE, *b = mem + RVA_XF_REG_SITE, *c = mem + RVA_XF_UNREG_SITE;
        CHK(!memcmp(a, "\x90\x90\x90\x90\x48\xb8", 6) && !memcmp(a + 6, &f1, 8) && a[14] == 0xff && a[15] == 0xd0);
        CHK(b[0] == 0x48 && b[1] == 0xb8 && !memcmp(b + 2, &f2, 8) && b[10] == 0xff && b[11] == 0xd0);
        CHK(c[0] == 0x48 && c[1] == 0xb8 && !memcmp(c + 2, &f3, 8) && c[10] == 0xff && c[11] == 0xd0);
        /* Ruecksprung landet wie beim Original direkt hinter dem Aufruf (0x780878 / 0x780897 / 0x780b03) */
        CHK(RVA_XF_LOAD_SITE + 16 == 0x780878 && RVA_XF_REG_SITE + 12 == 0x780897 && RVA_XF_UNREG_SITE + 12 == 0x780b03);
    }

    printf("--- 2. Laden im Hub: echter Ressourcenverwalter, Platzhalter (null/undefined/leer) nicht anfordern\n");
    reset_log();
    run_site(RVA_XF_LOAD_SITE, 16, (void *)0xdead, (void *)P153, (void *)2, (void *)1);
    printf("  %s\n", load_log);
    CHK(load_n == 1 && last_mgr == f_mgr && !strcmp(load_log, P153 ",2,1;"));
    run_site(RVA_XF_LOAD_SITE, 16, NULL, (void *)PNUL, (void *)2, (void *)1);
    run_site(RVA_XF_LOAD_SITE, 16, NULL, (void *)"data/ui/flash/FLASH_PLAT/duel_item/undefined.xfbin", (void *)2, (void *)1);
    run_site(RVA_XF_LOAD_SITE, 16, NULL, (void *)"data/ui/flash/FLASH_PLAT/duel_item/.xfbin", (void *)2, (void *)1);
    CHK(load_n == 1);
    run_site(RVA_XF_LOAD_SITE, 16, NULL, (void *)PMTR, (void *)2, (void *)1);
    CHK(load_n == 2 && !strcmp(load_log, P153 ",2,1;" PMTR ",2,1;"));
    CHK(xf_dummy("null.xfbin") && !xf_dummy("data/x/nullx.xfbin") && !xf_dummy("data/x/c_bat_null.xfbin"));

    printf("--- 3. Buchfuehrung im Hub: eigene Liste, Pfadobjekt wie das Original aufgeraeumt (kurz/lang)\n");
    PathObj po;
    reset_log();
    po_make(&po, P153);
    run_site(RVA_XF_REG_SITE, 12, (void *)0xdead, (void *)0xf11, po.b, NULL);
    CHK(reg_n == 0 && xf_count(P153) == 1 && po_cleared(&po));
    CHK(id_n == 1 && last_po == po.b && push_n == 1 && free_n == 1 && freed == po.heap && pop_n == 1);
    po_make(&po, P153);
    run_site(RVA_XF_REG_SITE, 12, NULL, (void *)0xf11, po.b, NULL);
    CHK(xf_count(P153) == 2 && po_cleared(&po));
    po_make(&po, "a/b.xfbin");                                                    /* kurz: kein Freigeben */
    reset_log();
    run_site(RVA_XF_REG_SITE, 12, NULL, (void *)0xf11, po.b, NULL);
    CHK(xf_count("a/b.xfbin") == 1 && po_cleared(&po) && id_n == 0 && free_n == 0);
    po_make(&po, PNUL);                                                           /* Platzhalter: nicht gemerkt */
    run_site(RVA_XF_REG_SITE, 12, NULL, (void *)0xf11, po.b, NULL);
    CHK(xf_count(PNUL) == 0 && po_cleared(&po) && xf_files() == 2);

    printf("--- 4. Entladen: Zaehler runter, 0 -> Eintrag weg, unbekannt/doppelt (close+unload) unschaedlich\n");
    reset_log();
    po_make(&po, P153);
    run_site(RVA_XF_UNREG_SITE, 12, NULL, (void *)0xf11, po.b, NULL);
    CHK(unreg_n == 0 && xf_count(P153) == 1 && po_cleared(&po) && free_n == 1);
    po_make(&po, "a/b.xfbin"); run_site(RVA_XF_UNREG_SITE, 12, NULL, (void *)0xf11, po.b, NULL);
    po_make(&po, "a/b.xfbin"); run_site(RVA_XF_UNREG_SITE, 12, NULL, (void *)0xf11, po.b, NULL);
    CHK(xf_count("a/b.xfbin") == 0 && xf_files() == 1 && po_cleared(&po));
    po_make(&po, P611); run_site(RVA_XF_UNREG_SITE, 12, NULL, (void *)0xf11, po.b, NULL);
    CHK(xf_count(P611) == 0 && xf_files() == 1);
    po_make(&po, P611); run_site(RVA_XF_REG_SITE, 12, NULL, (void *)0xf11, po.b, NULL);
    CHK(xf_count(P611) == 1 && xf_count(P153) == 1 && xf_files() == 2);

    printf("--- 5. Mit Hauptmenue-Verwalter: Original 0x7998f0/0x79c1b0, Liste/Pfadobjekt unberuehrt, null.xfbin geladen\n");
    *(void **)(mem + RVA_XFBIN_OWNER) = f_owner;
    reset_log();
    po_make(&po, PMTR);
    run_site(RVA_XF_REG_SITE, 12, NULL, (void *)0xf22, po.b, NULL);
    CHK(reg_n == 1 && last_owner == f_owner && last_film == (void *)0xf22 && last_po == po.b && !po_cleared(&po));
    run_site(RVA_XF_UNREG_SITE, 12, NULL, (void *)0xf22, po.b, NULL);
    CHK(unreg_n == 1 && last_owner == f_owner && xf_count(PMTR) == 0 && xf_files() == 2 && id_n == 0);
    run_site(RVA_XF_LOAD_SITE, 16, NULL, (void *)PNUL, (void *)2, (void *)1);
    CHK(load_n == 1 && !strcmp(load_log, PNUL ",2,1;"));                          /* Hauptmenue: wie nativ */
    *(void **)(mem + RVA_XFBIN_OWNER) = NULL;

    printf("--- 6. Hub-Ende: Reste wie ScriptUnloadXfbin entladen (Kennung 1 / 0 bei laufender Szene)\n");
    po_make(&po, P153); run_site(RVA_XF_REG_SITE, 12, NULL, (void *)0xf11, po.b, NULL);   /* 153 x2, 611 x1 */
    reset_log();
    xf_unload_all();
    printf("  %s\n", unload_log);
    CHK(unload_n == 3 && last_mgr == f_mgr && xf_files() == 0);
    CHK(!strcmp(unload_log, P153 ",1;" P153 ",1;" P611 ",1;"));
    po_make(&po, P611); run_site(RVA_XF_REG_SITE, 12, NULL, (void *)0xf11, po.b, NULL);
    scene_busy = 0x73; reset_log();
    xf_unload_all();
    CHK(unload_n == 1 && !strcmp(unload_log, P611 ",0;") && xf_files() == 0);
    scene_busy = 0;
    reset_log(); xf_unload_all(); CHK(unload_n == 0);                              /* nichts mehr da */
    po_make(&po, P611); run_site(RVA_XF_REG_SITE, 12, NULL, (void *)0xf11, po.b, NULL);
    *(void **)(mem + RVA_XF_SCENEMGR) = NULL; reset_log();
    xf_unload_all();
    CHK(unload_n == 1 && !strcmp(unload_log, P611 ",0;"));                         /* ohne Szenen-Verwalter: 0 */
    *(void **)(mem + RVA_XF_SCENEMGR) = f_scene;
    po_make(&po, P611); run_site(RVA_XF_REG_SITE, 12, NULL, (void *)0xf11, po.b, NULL);
    *(void **)(mem + RVA_XF_RESMGR) = NULL; reset_log();
    xf_unload_all();
    CHK(unload_n == 0 && xf_files() == 0);                                         /* ohne Verwalter nur vergessen */
    *(void **)(mem + RVA_XF_RESMGR) = f_rm;
    po_make(&po, P611); run_site(RVA_XF_REG_SITE, 12, NULL, (void *)0xf11, po.b, NULL);
    reset_log();
    nh_hub_ui_free();                                                              /* echter Weg beim Hub-Ende */
    CHK(unload_n == 1 && xf_files() == 0 && g_xf_logs == 0);

    printf("--- 7. Liste voll / Pfad zu lang: nichts kaputt\n");
    char buf[200];
    for (int i = 0; i < XF_MAX + 3; i++) { snprintf(buf, sizeof buf, "x/%02d.xfbin", i); xf_note(buf, 1); }
    CHK(xf_files() == XF_MAX && xf_count("x/63.xfbin") == 1 && xf_count("x/64.xfbin") == 0);
    memset(buf, 'a', 190); strcpy(buf + 190, ".xfbin");
    xf_unload_all(); xf_note(buf, 1); CHK(xf_files() == 0);

    printf("--- 8. Vorschalthaken: nur ohne Ressourcen-/Szenen-Verwalter ueberspringen; Rueckfall wie v40-v52\n");
    CHK(nh_xfbin_load_guard() == 0 && nh_xfbin_unload_guard() == 0);
    *(void **)(mem + RVA_XF_SCENEMGR) = NULL;
    CHK(nh_xfbin_load_guard() == 0 && nh_xfbin_unload_guard() == 1);
    *(void **)(mem + RVA_XF_SCENEMGR) = f_scene; *(void **)(mem + RVA_XF_RESMGR) = NULL;
    CHK(nh_xfbin_load_guard() == 1 && nh_xfbin_unload_guard() == 1);
    *(void **)(mem + RVA_XF_RESMGR) = f_rm;
    CHK(nh_xfbin_owner_guard() == 1);
    *(void **)(mem + RVA_XFBIN_OWNER) = f_owner; CHK(nh_xfbin_owner_guard() == 0); *(void **)(mem + RVA_XFBIN_OWNER) = NULL;
    reset_log();
    run_site(RVA_XF_LOAD_SITE, 16, NULL, (void *)P153, (void *)2, (void *)1);      /* Ressourcenverwalter fehlt nicht */
    *(void **)(mem + RVA_XF_RESMGR) = NULL;
    run_site(RVA_XF_LOAD_SITE, 16, NULL, (void *)P611, (void *)2, (void *)1);      /* ...und fehlt: kein Absturz */
    CHK(load_n == 1);
    *(void **)(mem + RVA_XF_RESMGR) = f_rm;

    printf("--- 9. Log-Begrenzung: hoechstens %d Lade-Zeilen je Hub-Besuch\n", XF_LOG_MAX);
    g_xf_logs = 0;
    for (int i = 0; i < XF_LOG_MAX + 10; i++) run_site(RVA_XF_LOAD_SITE, 16, NULL, (void *)P153, (void *)2, (void *)1);
    CHK(g_xf_logs == XF_LOG_MAX);
    xf_unload_all(); CHK(g_xf_logs == 0);

    printf(ok ? "ALLE TESTS OK\n" : "FEHLER\n");
    return !ok;
}
