/* Offline-Test DLL v6: kompletter Ninja-Heroes-Ablauf mit nachgebauten Spiel-Funktionen (echte Haken/Sprungbretter). */
#define DllMain DllMain_unused
#include "C:/Users/DEIN_NAME/Desktop/NSUNS4 Engine/ninja_heroes/dll/ninjaheroes.c"
#undef DllMain
#include <stdlib.h>
typedef long long (*Fn)(long long, long long, long long, long long);
static uint8_t ent[3][ENTRY_SIZE]; static uint8_t *vec[3];
static int removed_count, ctor_called, back_id = -1, in_stack_ret = 3;
static volatile int onenter_ran;
static uint8_t fake_node[0x30];
static uint8_t bg_node[0x30], bg_ref[0x30], bg_obj[0x80]; static int load_type = -1, bg_vis = -1, bg_prep;
static uint8_t *f_lookup(void *s, const char *n) { (void)s; return strcmp(n, "BattleModeSelectBg") ? fake_node : bg_node; }
/* v79: Kuerzel+Kostuem -> Datensatz (+4 Figur, +8 Kostuem) */
static uint8_t f_rec5[0x40];
static void *f_chara_rec(void *t, unsigned id) { (void)t; return id == 5 ? (void *)f_rec5 : NULL; } /* v80 */
static int f_code_rec(void *t, const char *c, uint8_t *r) {
    (void)t; memset(r, 0, 0x40);
    if (!strcmp(c, "1nrt02")) { *(int32_t *)(r + 4) = 46; *(int32_t *)(r + 8) = 2; return 1; }
    if (!strcmp(c, "1ssk00")) { *(int32_t *)(r + 4) = 47; *(int32_t *)(r + 8) = 0; return 1; }
    *(int32_t *)(r + 8) = -1; return 0; }
static void f_load(void *ui, int type) { (void)ui; load_type = type; }
static int f_load_active(void *ui) { (void)ui; return 0; }
static void f_bg_prep(void *bg) { bg_prep += bg == bg_obj; }
static void f_bg_vis(void *bg, int v) { if (bg == bg_obj) bg_vis = v; }
static void *f_alloc(size_t n, const char *f, int l) { (void)f; (void)l; return calloc(1, n); }
static void f_ctor(void *o) { ctor_called++; *(int *)((uint8_t *)o + 0xf0) = 0; }
static void f_insert(void *s, void *out, void *pair) { (void)s; (void)out; (void)pair; }
static void f_remove(void *s, int *owner, const char *n) { (void)s; (void)n; if (*owner) removed_count++; }
static uint32_t f_hash(const char *n) { (void)n; return 0x1234; }
static int f_in_stack(void *m, int id) { (void)m; return id == 7 ? in_stack_ret : 0; }
static void f_back(void *m, int id) { (void)m; back_id = id; }
static int nobj_init, str_assigned, str_inserted, model_vis = -1; static char str_val[64];
static void f_nobj(void *o) { (void)o; nobj_init++; }
static void f_assign(void *o, const char *s, size_t n) { (void)o; memcpy(str_val, s, n); str_val[n] = 0; str_assigned++; }
static void f_ins_str(void *st, int *ow, const char *n, void *o) { (void)st; (void)o; if (*ow && !strcmp(n, "advDemoId")) str_inserted++; }
static void f_model(void *m, int v) { (void)m; model_vis = v; }
static uint8_t *fake_adv; static int sub1, sub2;
static void *f_adv(void) { return fake_adv; }
static void f_sub1(void *a) { sub1 += a == fake_adv; }
static int loads, ready_val;
static int post_calls; static uint8_t fake_gm[0x300], fake_db[0x40];
static void f_post(void *x) { (void)x; post_calls++; }
static void *f_lookup_demo(void *db, const char *n) { return db == fake_db && !strcmp(n, NH_HUB_DEMO) ? (void *)fake_db : NULL; }
static void f_advload(void *a) { loads += a == fake_adv; }
static int f_ready(void *l) { (void)l; return ready_val; }
static void f_sub2(void *a) { sub2 += a == fake_adv; *(void **)((uint8_t *)a + 0x21070) = a; }
static int pool_index(const char *c);
static int is_ch(const char *n) { return pool_index(n) >= 0 && strcmp(n, g_hub_code); } /* v64 */
static int mv_n, anim_n, cam_n, fade_n, fade_frames; static float mv_x, mv_y, mv_z, dir_rz = -999.0f, cam_v[8];
static char anim_last[64];
/* v88: Online-Spieler-Darsteller nhop<NN> */
static int op_created[100], op_create_n, op_del_n, op_mv_n, op_motion_n, op_icon_new, op_icon_del;
static float op_mv[3]; static char op_create_args[160], op_motion_last[96];
static int op_idx(const char *n) { return !strncmp(n, "nhop", 4) && n[4] >= '0' && n[4] <= '9' ? atoi(n + 4) : -1; }
/* v54: Herausforderer Kakashi (2kks) - eigene Zaehler, damit die Hub-Figur-Pruefungen unveraendert bleiben */
static int nb_created, nb_create_n, nb_create_fail, nb_mv_n, nb_dir_n, nb_foot_v = -1, nb_motion_n, nb_reset_n;
static float nb_mv[3], nb_dir = -999.0f; static char nb_create_args[160], nb_motion_args[96];
static void f_mvcast(const char *n, float x, float y, float z, int a, int b) { (void)a; (void)b;
    if (op_idx(n) >= 0) { op_mv_n++; op_mv[0] = x; op_mv[1] = y; op_mv[2] = z; return; } /* v88 */
    if (is_ch(n)) { nb_mv_n++; nb_mv[0] = x; nb_mv[1] = y; nb_mv[2] = z; return; }
    mv_n++; mv_x = x; mv_y = y; mv_z = z; }
static void f_dircast(const char *n, float rx, float ry, float rz, int a, int b) { (void)rx; (void)ry; (void)a; (void)b;
    if (is_ch(n)) { nb_dir_n++; nb_dir = rz; return; }
    dir_rz = rz; }
static void f_motion(const char *n, const char *file, const char *anim, int64_t i) {
    if (op_idx(n) >= 0) { op_motion_n++; snprintf(op_motion_last, sizeof op_motion_last, "%s|%s", file, anim); return; } /* v88 */
    if (is_ch(n)) { nb_motion_n++; snprintf(nb_motion_args, sizeof nb_motion_args, "%s|%s|%lld", file, anim, (long long)i); return; }
    strcpy(anim_last, anim); anim_n++; }
static void f_nb_create(const char *n, const char *file, const char *chunk) {
    if (op_idx(n) >= 0) { op_create_n++; op_created[op_idx(n)] = 1; snprintf(op_create_args, sizeof op_create_args, "%s|%s|%s", n, file, chunk); return; } /* v88 */
    nb_create_n++; snprintf(nb_create_args, sizeof nb_create_args, "%s|%s|%s", n, file, chunk);
    if (!nb_create_fail && !strcmp(n, "2kks")) nb_created = 1; }
static void f_nb_foot(const char *n, int v) { if (is_ch(n)) nb_foot_v = v; }
static void f_nb_reset(const char *n) { nb_reset_n += is_ch(n); }
static int del_cast_n, del_anm_n; /* v64 */
static void f_del_cast(const char *n) { if (op_idx(n) >= 0) { op_del_n++; op_created[op_idx(n)] = 0; return; } /* v88 */ del_cast_n++; if (!strcmp(n, "2kks")) nb_created = 0; }
static int wk_idx(const char *n);
static int wk_gone_t[NH_WALK_N > 0 ? NH_WALK_N : 1], wk_del_n, wk_new_n, wk_posgone, wk_newbad, aura_new_n, aura_pos_n, aura_del_n;
static int pg_del_n; /* v85 */
static void f_del_anm(const char *n) {
    if (!strncmp(n, "nhop", 4)) { op_icon_del++; return; } /* v88 */
    if (!strncmp(n, "nh_pose_aura", 12)) { pg_del_n++; return; } /* v85 */
    del_anm_n++;
    int i = wk_idx(n);
    if (i >= 0) { wk_gone_t[i] = 1; wk_del_n++; } /* v82: Laeufer weit weg */
    if (!strcmp(n, FL_AURA_NAME)) aura_del_n++;
}
static void f_cam(float ex, float ey, float ez, float tx, float ty, float tz, float fov, float roll) {
    cam_v[0] = ex; cam_v[1] = ey; cam_v[2] = ez; cam_v[3] = tx; cam_v[4] = ty; cam_v[5] = tz; cam_v[6] = fov; cam_v[7] = roll; cam_n++; }
static void f_fade(int c, int fr, float a, float b) { (void)c; (void)a; (void)b; fade_n++; fade_frames = fr; }
/* v45: laufende Bewohner - ccSetAnmPosition/-Rotation-Kerne nachgebaut */
static int wk_pos_n, wk_rot_n, wk_badname, wk_fast, wk_badyaw, wk_moved;
static float wk_p[NH_WALK_N > 0 ? NH_WALK_N : 1][3], wk_r[NH_WALK_N > 0 ? NH_WALK_N : 1];
static int wk_seen[NH_WALK_N > 0 ? NH_WALK_N : 1];
static int wk_idx(const char *n) {
    for (int i = 0; i < NH_WALK_N; i++) if (!strcmp(n, nh_walk_def[i].name)) return i;
    return -1;
}
/* v56: Leuchten + !-Zeichen des Herausforderers */
static int fx_create_n, fx_pos_n, fx_rot_n, fx_bad, fx_bones_on, fx_bone_n, fx_slot = -1;
static char fx_create_args[64][128];
static float fx_p[5][3], fx_rot[3];
static uint8_t fx_icon_obj[0x100], fx_icon_t[0x100], fx_player[0x300];
static void *fx_vt[0x200];
static int fx_idx(const char *n) { /* v64: nh_nb<Platz>_aura<0..3> / nh_nb<Platz>_icon */
    if (strncmp(n, "nh_nb", 5) || n[5] < '0' || n[5] > '4' || n[6] != '_') return -1;
    fx_slot = n[5] - '0';
    if (!strncmp(n + 7, "aura", 4) && n[11] >= '0' && n[11] <= '3' && !n[12]) return n[11] - '0';
    return strcmp(n + 7, "icon") ? -1 : 4;
}
static int tv_new_n, tv_rot_n, tv_bad, pg_new_n, pg_pos_n; static float tv_rz; /* v85 */
static void f_anm_create(const char *n, const char *file, const char *anm, float x, float y, float z) {
    if (!strncmp(n, "nhop", 4)) { op_icon_new += !strcmp(anm, NB_FX_ICON_ANM); return; } /* v88 */
    if (!strncmp(n, "nh_pose_aura", 12)) { pg_new_n += !strcmp(anm, NB_FX_AURA_ANM); return; } /* v85 */
    if (!strcmp(n, TV_OBJ)) { tv_new_n++; tv_bad += strcmp(file, WK_FILE) || strcmp(anm, TV_ANM) || x != TV_X || y != TV_Y; return; }
    if (!strcmp(n, TV_ICON)) { tv_bad += strcmp(anm, NB_FX_ICON_ANM) != 0; return; }
    int w = wk_idx(n);
    if (w >= 0) { /* v82: Laeufer wieder in der Naehe */
        if (strcmp(file, WK_FILE) || strcmp(anm, n) || !wk_gone_t[w]) wk_newbad++;
        wk_gone_t[w] = 0; wk_new_n++; wk_seen[w] = 0; wk_p[w][0] = x; wk_p[w][1] = y; wk_p[w][2] = z;
        return;
    }
    if (!strcmp(n, FL_AURA_NAME)) { aura_new_n += !strcmp(file, FL_AURA_FILE) && !strcmp(anm, FL_AURA_ANM); return; }
    int i = fx_idx(n);
    if (i < 0 || fx_create_n >= 64) { fx_bad++; return; }
    snprintf(fx_create_args[fx_create_n++], 128, "%s|%s|%s", n, file, anm);
    if (fx_slot) return;
    fx_p[i][0] = x; fx_p[i][1] = y; fx_p[i][2] = z;
}
static void *f_anm_find(void *sm, const char *n) { (void)sm; return !strcmp(n, "nh_nb0_icon") && fx_create_n ? fx_icon_obj : NULL; }
static void fx_rot1(float v[3], int axis, float deg) { /* Drehung um -deg (rechtshaendig) um die Achse */
    float t = -deg * FL_PI / 180.0f, c = cosf(t), sn = sinf(t), x = v[0], y = v[1], z = v[2];
    if (axis == 0) { v[1] = c * y - sn * z; v[2] = sn * y + c * z; }
    else if (axis == 1) { v[0] = c * x + sn * z; v[2] = -sn * x + c * z; }
    else { v[0] = c * x - sn * y; v[1] = sn * x + c * y; }
}
static void fx_rot_build(float rx, float ry, float rz) { /* v59: wie das Spiel (0x535a70): erst rz, dann ry, dann rx */
    float *m = (float *)(fx_icon_t + 0x4c);
    memset(m, 0, 64); m[15] = 1.0f;
    for (int i = 0; i < 3; i++) {
        float v[3] = {i == 0, i == 1, i == 2};
        fx_rot1(v, 2, rz); fx_rot1(v, 1, ry); fx_rot1(v, 0, rx);
        m[i * 4] = v[0]; m[i * 4 + 1] = v[1]; m[i * 4 + 2] = v[2];
    }
    *(int32_t *)(fx_icon_t + 0xa4) = 0;
}
static int f_bone(void *m, float *out, const char *bone) {
    static const char *nm[5] = {"l forearm", "r forearm", "l thigh", "r thigh", "head"};
    static const float off[5][3] = {{-5, 20, 98}, {-5, -20, 98}, {0, 10, 75}, {0, -10, 75}, {0, 0, 160}};
    fx_bone_n++;
    if (m != fx_player || !fx_bones_on) return 0;
    for (int i = 0; i < 5; i++)
        if (!strcmp(bone, nm[i])) {
            if (fx_bones_on == 2) { out[0] = out[1] = out[2] = 0.0f; return 1; } /* Knochen noch nicht gestellt */
            out[0] = g_nbs[0].cx + off[i][0]; out[1] = g_nbs[0].cy + off[i][1]; out[2] = g_nbs[0].cz + off[i][2];
            return 1;
        }
    return 0;
}
static void f_anm_pos(const char *n, float x, float y, float z) {
    if (!strcmp(n, FL_AURA_NAME)) { aura_pos_n++; return; } /* v82 */
    if (!strncmp(n, "nh_pose_aura", 12)) { pg_pos_n++; return; } /* v85 */
    if (!strncmp(n, "nh_travel", 9)) { tv_bad++; return; }   /* v85: steht still */
    int i = wk_idx(n);
    if (i >= 0 && wk_gone_t[i]) wk_posgone++; /* v82: geloeschter Laeufer darf nicht bewegt werden */
    if (fx_idx(n) >= 0) { fx_pos_n++; if (fx_slot) return; fx_p[fx_idx(n)][0] = x; fx_p[fx_idx(n)][1] = y; fx_p[fx_idx(n)][2] = z; return; }
    wk_pos_n++;
    if (i < 0) { wk_badname++; return; }
    if (wk_seen[i]) {
        float dx = x - wk_p[i][0], dy = y - wk_p[i][1], d = sqrtf(dx * dx + dy * dy);
        if (d > nh_walk_def[i].speed + 0.01f) wk_fast++;                 /* nie schneller als Storm-4-Tempo */
        if (d > 0.5f * nh_walk_def[i].speed) {                            /* laeuft: Blick = Richtung + 90 (+-Wende) */
            wk_moved++;
            float a = atan2f(dy, dx) * 180.0f / FL_PI + 90.0f, e = fl_angdiff(a, wk_r[i]);
            if (e > 61.0f + WK_TURN || e < -61.0f - WK_TURN) wk_badyaw++; /* Drehung kommt nach dem Ort (+1 Schritt) */
        }
    }
    wk_seen[i] = 1; wk_p[i][0] = x; wk_p[i][1] = y; wk_p[i][2] = z;
}
static void f_anm_rot(const char *n, float rx, float ry, float rz) {
    if (!strcmp(n, FL_AURA_NAME)) return; /* v82 */
    if (!strcmp(n, TV_OBJ)) { tv_rot_n++; tv_rz = rz; if (rx != 0.0f || ry != 0.0f) tv_bad++; return; } /* v85 */
    if (!strcmp(n, TV_ICON)) return;
    int i = wk_idx(n);
    if (fx_idx(n) == 4 && fx_slot == 0) { fx_rot_n++; fx_rot[0] = rx; fx_rot[1] = ry; fx_rot[2] = rz; fx_rot_build(rx, ry, rz); return; }
    wk_rot_n++;
    if (i < 0 || rx != 0.0f || ry != 0.0f) { wk_badname++; return; }
    wk_r[i] = rz;
}
static SHORT pad_ly, pad_lx; static WORD pad_btn; static BYTE pad_rt;
static DWORD WINAPI f_xinput(DWORD u, void *st) {
    if (u) return ERROR_DEVICE_NOT_CONNECTED;
    NhPad *p = st; memset(p, 0, sizeof *p); p->ly = pad_ly; p->lx = pad_lx; p->buttons = pad_btn; p->rt = pad_rt; return ERROR_SUCCESS; }
/* v76: Titel-Attrappen (Sammlungsliste Art 1, Titel-Text) */
static void *ti_vt[1]; static uint8_t *ti_type(void *it) { (void)it; return g_base + RVA_TITLE_TYPE; }
static struct { void **vt; int kind; } ti_items[6];
static int ti_freed, ti_compose_n; static char ti_heap[64];
static void f_ti_ctor(void *o) { memset(o, 0, 0x18); }
/* v77: Abzeichen-Eintraege (Liste Art 7): Typ RVA_BADGE_TYPE, Felder wie collectNameParam */
static uint8_t *bd_type(void *it) { (void)it; return g_base + RVA_BADGE_TYPE; }
static void *bd_vt[1]; static uint8_t bd_items[3][0xa8];
static int f_bd_index(void *coll, int kind, int id) { (void)coll; return kind == 1 ? id + 1000 : kind == 7 && id == 5 ? 1 : -1; }
static int f_bd_grade(void *it) { return it == bd_items[1] ? 0 : 1; }
static int f_bd_grade2(void *it) { (void)it; return 2; }
static int f_bd_cry(void *it) { (void)it; return 0; }
static const char *f_bd_text(const char *k) { return !strcmp(k, "Medal_140") ? "Beinaheunfall" : "Abzeichen"; }
static void f_ti_list(void *coll, uint8_t *vec, int kind) {
    (void)coll;
    if (kind == 7) {
        void **arr = malloc(3 * sizeof(void *));
        bd_vt[0] = (void *)bd_type;
        static const char *keys[3] = {"Medal_001", "Medal_140", "Medal_002"};
        for (int i = 0; i < 3; i++) {
            uint8_t *it = bd_items[i]; memset(it, 0, sizeof bd_items[i]);
            *(void ***)it = bd_vt; *(const char **)(it + 0x10) = keys[i]; *(int32_t *)(it + 0x40) = 21;
            *(const char **)(it + 0x48) = "colbadge_icon003"; *(int32_t *)(it + 0x50) = 114; *(int32_t *)(it + 0x54) = 125;
            for (int k = 0; k < 18; k++) *(int32_t *)(it + 0x5c + 4 * k) = k < 2 ? k : -1;
            arr[i] = it;
        }
        *(void ***)(vec + 0x18) = arr; *(void ***)(vec + 0x20) = arr + 3; *(void ***)(vec + 0x28) = arr + 3;
        return;
    }
    if (kind != 1) return;
    void **arr = malloc(6 * sizeof(void *));
    ti_vt[0] = (void *)ti_type;
    for (int i = 0; i < 6; i++) { ti_items[i].vt = ti_vt; ti_items[i].kind = i % 3; arr[i] = &ti_items[i]; } /* 0 A, 1 B, 2 keins */
    *(void ***)(vec + 0x18) = arr; *(void ***)(vec + 0x20) = arr + 6; *(void ***)(vec + 0x28) = arr + 6;
}
static int f_ti_isA(void *it) { return ((int *)it)[2] == 0; }
static int f_ti_isB(void *it) { return ((int *)it)[2] == 1; }
static int f_ti_ctx(void *v) { (void)v; return 7; }
static void f_ti_noop_i(int c) { (void)c; }
static void f_ti_free(void *p) { ti_freed++; free(p); }
static void f_ti_noop(void) {}
static void f_ti_compose(uint8_t *o, int a, int b) {
    ti_compose_n++;
    snprintf(ti_heap, sizeof ti_heap, "Titel %d+%d mit langem Text", a, b);
    *(char **)(o + 0x18) = ti_heap; *(uint64_t *)(o + 0x28) = strlen(ti_heap); *(uint64_t *)(o + 0x30) = 63;
}
static char bh_calls[2048]; static double bh_x = -1; static int bh_unload, bh_y_n, bh_names_off; /* v64, v67 */
static int np_made; /* v58: Namensschild-Filme (zaehlen in mm_ctor/mm_rel mit) */
static int np_root = 1, np_setname, np_set, np_badobj, np_unload; static char np_name[64]; static double np_x, np_y, np_half, np_sc; /* v58, v67 Groesse */
static int mm_req, mm_ready, mm_ctor, mm_init, mm_unload, mm_dtor, mm_rel, mm_root, mm_setup; static float mm_x, mm_y, mm_rot;
static char mm_calls[512]; static void *mm_vt[4];
static void *f_mm_loader(const char *n) { (void)n; static int l; return &l; }
static void f_mm_req(void *l, const char *p, int z) { (void)l; (void)z; mm_req += !strcmp(p, MM_PATH) + 10 * !strcmp(p, MM_TEX); }
static int f_mm_loaded(void *l, const char *p) { (void)l; return strcmp(p, HUD_PATH) ? mm_ready : 0; }
static void f_mm_dtor(void *o, int fl) { mm_dtor++; if (fl & 1) free(o); }
static uint8_t np_head[0x40], np_node[0x40], np_film[8]; /* v59: Film-Verzeichnis [ui+0x30] */
static uint32_t f_np_hash(const char *p) { (void)p; return 0x5151; }
static int cut_gone; /* v85b: Beute-Einblendung fehlt */
static double loot_cf = 1; /* v87: Zeitstrahl-Bild von all_cutin_get */
static void f_np_getobj(void *film, GfxVal *out, const char *path) {
    if (film == np_film && np_root && (!strcmp(path, NP_OBJ) || !strcmp(path, BH_ROOT ".all_net2p"))) { gv(out, 8); out->v.i = 1; }
    if (film == np_film && !cut_gone && strstr(path, "all_cutin_get")) {
        size_t L = strlen(path);
        if (L > 13 && !strcmp(path + L - 13, ".currentFrame")) { gv(out, 5); out->v.d = loot_cf; return; } /* v87 */
        if (strstr(path, "_currentframe")) return; /* AS3: undefined -> Ausweich-Name */
        gv(out, 8); out->v.i = 1; } /* v85b */
}
static void f_mm_ctor(void *o) { mm_ctor++; mm_vt[0] = (void *)f_mm_dtor; *(void ***)o = mm_vt; *(uint8_t **)((uint8_t *)o + 0x30) = np_head; }
static void *f_mm_init(void *ui, void **h, const char *p, int a, int b, int c) { static int film; np_made += !strcmp(p, NP_PATH) || !strcmp(p, NP_PATH3); /* v83: Suche-Gegner-Schild */ mm_init += ui && !strcmp(p, MM_PATH) && a == 1 && b == 4 && c == 0; *h = &film; return h; }
static void f_mm_rel(void *h) { (void)h; mm_rel++; }
static void f_mm_unload(void *ui, const char *p) { (void)ui; mm_unload += !strcmp(p, MM_PATH); np_unload += !strcmp(p, NP_PATH); bh_unload += !strcmp(p, BH_PATH); }
static void f_gv_dtor(void *v) { (void)v; }
/* v61: Ressourcenverwalter fuer die Herausforderer-Dateien */
static uint8_t fake_rm[0x40], fake_rmlist[0x40];
static int res_load_n, res_unload_n, res_ready = 1; static char res_loads[512], res_unloads[512];
static void f_res_load(void *l, const char *p, int a, int b) { /* v64: Puffer begrenzt (viele Herausforderer) */
    (void)l; res_load_n++;
    if (strlen(res_loads) + strlen(p) + 3 < sizeof res_loads) { strcat(res_loads, p); strcat(res_loads, a == 2 && b == 1 ? ";" : "?;"); } }
static void f_res_unload(void *l, const char *p, int fl) { (void)l; (void)fl; res_unload_n++;
    if (strlen(res_unloads) + strlen(p) + 2 < sizeof res_unloads) { strcat(res_unloads, p); strcat(res_unloads, ";"); } }
static int f_res_isloaded(void *l, const char *p) { (void)l; (void)p; return res_ready; }
/* v81: Hub-Figur Farbe + Zubehoer */
static uint8_t hx_castbuf[0xe00], hx_player[0x1000], hx_pm[0x3400], hx_mdlobj[0x10];
static int hx_color_n, hx_color_v, hx_exists_ret = 1, hx_idx_c, hx_idx_k, hx_prm_n, hx_create_n, hx_refresh_n, hx_clear_n, hx_clear_c;
static char hx_create_names[128], hx_create_att[24];
static const char *f_hx_mname(int c, int k) { return c == 25 && k == 5 ? "8itb" : c == 25 && k == 0 ? "2itc" : NULL; }
static void *f_hx_castfind(void *s, const char *n) { (void)s; return !strcmp(n, "2itc") ? hx_castbuf : NULL; }
static void f_hx_color(void *pm, int c) { hx_color_n += pm == hx_pm; hx_color_v = c; }
static int f_hx_exists(const char *p) { (void)p; return hx_exists_ret; }
static int f_hx_index(void *t, int *c, int *k) { (void)t; hx_idx_c = *c; hx_idx_k = *k; return 3; }
static void f_hx_prm(void *m, int c, int k, const char *b) { (void)m; (void)c; (void)k; hx_prm_n += !strcmp(b, "bod1"); }
static void *f_hx_handle(void *m, const char *p) { (void)m; return strstr(p, "accessory/") ? (void *)hx_mdlobj : NULL; }
static void f_hx_create(void *mgr, void *xf, void *mo, const char *nm, const char *att, int slot, int side, int chara, int z) {
    (void)mgr; (void)xf; (void)z;
    if (mo == hx_mdlobj && side == 0 && chara == 25) { hx_create_n++; strcat(hx_create_names, nm); strcat(hx_create_names, slot == 0 ? "@0;" : "@x;"); }
    snprintf(hx_create_att, sizeof hx_create_att, "%s", att); }
static void f_hx_refresh(void *m, int side, int c) { (void)m; hx_refresh_n += side == 0 && c == 25; }
static void f_hx_clear(void *m, int side, int c) { (void)m; hx_clear_n += side == 0; hx_clear_c = c; }
static int pool_index(const char *c) { for (int i = 0; i < NB_POOL_N; i++) if (!strcmp(nb_pool[i].code, c)) return i; return -1; }
/* v63: Symbolname je Figur (0x598420) */
static uint8_t fake_cmgr[0x10];
static const char *f_char_icon(void *m, int chara, int costume) {
    (void)costume; return m != fake_cmgr ? NULL : chara == 47 ? "ssk1" : chara == 18 ? "kks1" : ""; }
/* v60: Kampfvorgaben (duel_terms) - Aufrufe als Text "objekt-ende|funktion(args);" */
#define DT_TEST_PATH "data/ui/flash/FLASH_PLAT/duel_terms/duel_terms.swf"
static char dt_calls[2048]; static int dt_vis = -1, dt_set_n; static char dt_vis_obj[96];
static void dt_log(const char *o, const char *fn, GfxVal *a, int n) {
    char b[256]; const char *oe = strrchr(o, '.');
    snprintf(b, sizeof b, "%s|%s(", oe ? oe + 1 : o, fn); strcat(dt_calls, b);
    for (int i = 0; i < n; i++) {
        if (a[i].type == 6) snprintf(b, sizeof b, "'%s'", a[i].v.s);
        else if (a[i].type == 5) snprintf(b, sizeof b, "%g", a[i].v.d);
        else if (a[i].type == 2) snprintf(b, sizeof b, "%s", (a[i].v.i & 0xff) ? "true" : "false");
        else snprintf(b, sizeof b, "?%d", a[i].type);
        strcat(dt_calls, b); if (i + 1 < n) strcat(dt_calls, ",");
    }
    strcat(dt_calls, ");");
}
static char loot_m_str[128]; static double loot_y = -1; /* v78 */
static double loot_x_txt = -1, loot_x_icon = -1, loot_x_eff = -1, loot_tw = 140.0; static int loot_tw_n; /* v85 */
static double loot_a_txt = -1, loot_a_icon = -1; /* v87 */
static int nj_scale_n; /* v71 */
static void f_ui_set(void *ui, const char *p, const char *o, const char *m, GfxVal *v) {
    (void)ui;
    if (!strcmp(p, IT_PATH) && strstr(o, ".dmy_item") && !strcmp(m, "scaleY") && v->type == 5 && v->v.d == NJ_ICON_SCALE) { nj_scale_n++; return; }
    if (!strcmp(m, "m_str") && v->type == 6) { snprintf(loot_m_str, sizeof loot_m_str, "%s", v->v.s); return; } /* v70 */
    if (!strcmp(m, "y") && v->type == 5 && !strcmp(o, "_root.all_nut.all_cutin_get")) { loot_y = v->v.d; return; } /* v78 */
    if (!strcmp(m, "x") && v->type == 5 && !strncmp(o, "_root.all_nut.all_cutin_get.", 28)) { /* v85 */
        if (!strcmp(o + 28, "mc_item_txt")) loot_x_txt = v->v.d;
        else if (!strcmp(o + 28, "dmy_icon_mtr")) loot_x_icon = v->v.d;
        else if (!strcmp(o + 28, "mc_eff")) loot_x_eff = v->v.d;
        return; }
    if (!strcmp(m, "alpha") && v->type == 5 && !strncmp(o, "_root.all_nut.all_cutin_get.", 28)) { /* v87 */
        if (!strcmp(o + 28, "mc_item_txt")) loot_a_txt = v->v.d;
        else if (!strcmp(o + 28, "dmy_icon_mtr")) loot_a_icon = v->v.d;
        return; }
    if (!strcmp(p, BH_PATH)) { if (!strcmp(m, "x") && v->type == 5 && strstr(o, "all_net1p.nh_rank")) bh_x = v->v.d;
        if (!strcmp(m, "y") && v->type == 5 && strstr(o, ".nh_rank") && v->v.d == BH_RANK_Y2) bh_y_n++; return; }
    if (!strcmp(p, BH_GAUGE_FILM)) { if (!strcmp(m, "alpha") && v->type == 5 && v->v.d == 0.0 && strstr(o, ".dmy_name")) bh_names_off++; return; } /* v67 */
    if (!strcmp(m, "visible") && v->type == 2) { dt_vis = (int)(v->v.i & 0xff); snprintf(dt_vis_obj, sizeof dt_vis_obj, "%s", o); dt_set_n++; }
}
static char stk_calls[1024]; /* v69: "1p.t=3;" */
static uint8_t fake_scene_for_tf[0x200];
static char nj_calls[256]; /* v71: Aufrufe an start_item nach dem Erwachen-Fenster */
static void f_mm_invoke(void *ui, const char *p, const char *o, const char *fn, GfxVal *res, GfxVal *a, int n) {
    (void)ui;
    if (strstr(p, "cutin_get") && !strcmp(o, "_root.all_nut.all_cutin_get.mc_item_txt.txt_mtr") && !strcmp(fn, "GetTextFieldWidth")) {
        loot_tw_n++; if (res) { res->type = 5; res->v.d = loot_tw; } return; } /* v85 */
    if (!strcmp(p, IT_PATH) && !strcmp(o, "_root.all_nut") && strlen(nj_calls) + strlen(fn) + 2 < sizeof nj_calls) {
        strcat(nj_calls, fn); strcat(nj_calls, ";");
    }
    if (!strcmp(p, "duel_cmn")) { /* v69 Werkzeug-Anzahl */
        const char *q = strstr(o, "all_item_"), *g = strstr(o, "mc_item_gauge_");
        char b[64];
        if (q && g && !strcmp(fn, "SetText") && n == 1 && a[0].type == 6 && strlen(stk_calls) < sizeof stk_calls - 64) {
            snprintf(b, sizeof b, "%.2s.%c=%s;", q + 9, g[14], a[0].v.s); strcat(stk_calls, b);
        }
        return;
    }
    if (!strcmp(p, DT_TEST_PATH)) { dt_log(o, fn, a, n); return; } /* v60 */
    if (!strcmp(p, BH_PATH)) { /* v64 */
        char sv[2048]; strcpy(sv, dt_calls); dt_calls[0] = 0; dt_log(o, fn, a, n);
        if (strlen(bh_calls) + strlen(dt_calls) < sizeof bh_calls) strcat(bh_calls, dt_calls);
        strcpy(dt_calls, sv);
        if (!strcmp(fn, "GetTextFieldWidth") && res) { res->type = 5; res->v.d = 200.0; }
        return;
    }
    if (!strcmp(p, NP_PATH) || !strcmp(p, NP_PATH2)) { /* v58, v66 */
        if (strcmp(o, NP_OBJ)) { np_badobj++; return; }
        if (!np_root) return;
        if (!strcmp(fn, "SetName") && n == 1 && a[0].type == 6) { snprintf(np_name, sizeof np_name, "%s", a[0].v.s); np_setname++; }
        else if (!strcmp(fn, "Set3Line") && n == 4 && a[0].type == 5 && a[2].type == 5 && a[3].type == 5) {
            np_x = a[0].v.d; np_y = a[1].v.d; np_half = a[2].v.d; np_sc = a[3].v.d; np_set++;
            if (res) { res->type = 2; res->v.i = 1; }
        } else np_badobj++;
        return;
    }
    if (strcmp(p, MM_PATH) || strcmp(o, MM_OBJ)) return;
    if (!strcmp(fn, "GetSelect")) { if (mm_root) { res->type = 3; res->v.i = 0; } return; }
    if (!strcmp(fn, "SetPlayerPos") && n == 2 && a[0].type == 5) { mm_x = (float)a[0].v.d; mm_y = (float)a[1].v.d; return; }
    if (!strcmp(fn, "SetPlayerDirc") && n == 2 && a[0].type == 5) { mm_rot = (float)a[0].v.d; return; }
    mm_setup++; strcat(mm_calls, fn); strcat(mm_calls, n && a[0].type == 6 ? a[0].v.s : ""); strcat(mm_calls, ";");
}
static int st_init, st_upd, st_fin, st_del; static uint8_t st_cb[0x60]; static void *st_vt[8];
static void f_st_dtor(void *o, int fl) { st_del++; if (fl & 1) free(o); }
static void f_st_upd(void *o) { (void)o; st_upd++; }
static void f_st_init(uint8_t *o, int a, int b, int c) { (void)a; (void)b; (void)c; st_init++; memset(st_cb, 0, sizeof st_cb);
    *(int *)(st_cb + 0x18) = -1; *(int *)(st_cb + 0x38) = -1; *(uint8_t **)(o + 0x50) = st_cb; }
static void f_st_fin(void *o) { (void)o; st_fin++; }
static void f_st_ctor(void *o) { st_vt[0] = (void *)f_st_dtor; st_vt[3] = (void *)f_st_upd; st_vt[4] = (void *)f_st_init; st_vt[5] = (void *)f_st_fin; *(void ***)o = st_vt; }
/* v44: Kopfzeile (xcmn_header) + Unschaerfe nachgebaut */
static int xh_ctor, xh_load, xh_dtor, xh_rel, blur_on_n, blur_off_n; static char xh_calls[512]; static void *xh_vt[4];
static float blur_f[5]; static int blur_i[3];
static uint8_t fake_blur[0x100]; static float blur_samp[4]; static int blur_samp_n; /* v48 */
static int f_fx_on(void) { return 1; }
static int f_bg_ctor_n, f_bg_del_n, f_bg_prio; static char f_bg_ctrl[64]; static void *f_bg_vt[2]; /* v73c */
static void f_bg_del(void *o, int f) { (void)o; (void)f; f_bg_del_n++; }
static void *f_bg_ctor(void *o, const char *ctrl, int a, int prio, const char *draw, int b, int prio2) {
    (void)a; (void)draw; (void)b; (void)prio2; f_bg_ctor_n++; f_bg_prio = prio; snprintf(f_bg_ctrl, sizeof f_bg_ctrl, "%s", ctrl);
    f_bg_vt[0] = (void *)f_bg_del; *(void ***)o = f_bg_vt; return o; }
static uint8_t fake_bgm[0x100]; static int bgm_play_n, bgm_stop_n, bgm_cue = -9, bgm_slot = -9, bgm_list = -9; static float bgm_fade; /* v48 */
static void f_bgm_play(uint8_t *m, int cue, int slot, float fade, int list) {
    bgm_play_n++; bgm_cue = cue; bgm_slot = slot; bgm_fade = fade; bgm_list = list; *(int32_t *)(m + 0x84 + 4 * slot) = cue; }
static void f_bgm_stop(uint8_t *m, int slot) { bgm_stop_n++; *(int32_t *)(m + 0x84 + 4 * slot) = -1; }
static int se_cancel_n; static void f_se_cancel(void) { se_cancel_n++; } /* v83 */
static void f_blur_samp(float v) { if (blur_samp_n < 4) blur_samp[blur_samp_n] = v; blur_samp_n++; *(float *)(fake_blur + 0xcc) = v; }
static void xh_log(const char *t) { strcat(xh_calls, t); }
static void f_xh_dtor(void *o, int fl) { xh_dtor++; if (fl & 1) free(o); }
static void f_xh_ctor(void *o) { xh_ctor++; xh_vt[0] = (void *)f_xh_dtor; *(void ***)o = xh_vt; }
static void f_xh_load(void *o, int m) { (void)o; xh_load += m == 5; }
static void f_xh_init(void *o, int n) { (void)o; char b[32]; sprintf(b, "Init%d;", n); xh_log(b); }
static void f_xh_title(void *o, int n) { (void)o; char b[32]; sprintf(b, "Title%d;", n); xh_log(b); }
static uint32_t *f_pad_now; /* v68 */
/* v68 Beute im Kampf */
static float f_loot_l[2] = {1, 1};
static float f_loot_life(void *p);
static float f_loot_max(void *p) { (void)p; return 100.0f; }
static void *f_loot_vt[0xcd8 / 8];
static void *f_loot_pl[2][2];
static void *f_loot_player(uint8_t *rec, int k) { (void)k; extern uint8_t *f_loot_set; return f_loot_pl[(rec - f_loot_set - 0x18) / 0x90]; }
static float f_loot_life(void *p) { return f_loot_l[p == (void *)f_loot_pl[1] ? 1 : 0] * 100.0f; }
uint8_t *f_loot_set;
static int f_loot_ball, f_loot_req; static void *f_loot_info; static uint32_t f_loot_crc;
static void f_loot_ball_fn(void *m, int t) { (void)m; f_loot_ball += t == 0; }
static void f_loot_req_fn(void *ui, void *info, int n) { (void)ui; f_loot_req += info == f_loot_info && n == 1; }
static void *f_loot_lookup(void *m, uint32_t crc) { (void)m; f_loot_crc = crc; return f_loot_info; }
static uint8_t f_eat_pl[3][0x11760]; static int f_eat_players; static char f_eat_log[256]; /* v68 gegessene Items */
static void *f_btl_player(int team, int k) { return team == 1 && k < f_eat_players ? f_eat_pl[k] : NULL; }
static void f_cond_add(void *h, int id, int dur, float v) {
    char b[48]; sprintf(b, "%d:%x,%d,%.0f;", h == f_eat_pl[0] ? 0 : h == f_eat_pl[1] ? 1 : 9, id, dur, v); strcat(f_eat_log, b);
}
static __attribute__((unused)) uint32_t f_pad_press(void *p) { (void)p; return f_pad_now[0]; }
static __attribute__((unused)) uint32_t f_pad_repeat(void *p) { (void)p; return f_pad_now[1]; }
static __attribute__((unused)) void f_pad_fn_press(void *a, uint8_t *r) { (void)a; *(uint32_t *)(r + 0x20) = f_pad_now[0]; *(uint32_t *)(r + 0x18) = 4; }
static __attribute__((unused)) void f_pad_fn_repeat(void *a, uint8_t *r) { (void)a; *(uint32_t *)(r + 0x20) = f_pad_now[1]; *(uint32_t *)(r + 0x18) = 4; }
static void f_xh_money(void *o, int m, int d) { (void)o; char b[48]; sprintf(b, "Money%d,%d;", m, d); xh_log(b); }
static void f_xh_bp(void *o, int m, int d) { (void)o; char b[48]; sprintf(b, "BP%d,%d;", m, d); xh_log(b); }   /* v68 */
static void f_xh_rank(void *o, int m, int d) { (void)o; char b[48]; sprintf(b, "Rank%d,%d;", m, d); xh_log(b); }
static void f_xh_in(void *o) { (void)o; xh_log("In;"); }
static void f_xh_out(void *o) { (void)o; xh_log("Out;"); }
static void f_xh_rel(void *o) { (void)o; xh_rel++; }
static void f_blur_set(int ty, float a, float b, float c, float d, float e, int i, int j) {
    blur_on_n++; blur_i[0] = ty; blur_f[0] = a; blur_f[1] = b; blur_f[2] = c; blur_f[3] = d; blur_f[4] = e; blur_i[1] = i; blur_i[2] = j; }
static void f_blur_init(int ty, float a, float b, float c, float d, float e) { blur_off_n += ty == 0 && a == 0 && b == 0 && c == 0 && d == 0 && e == 0; }
static int count_lines_in(const char *file, const char *needle) {
    FILE *f = fopen(file, "r"); char line[256]; int n = 0;
    if (!f) return 0;
    while (fgets(line, sizeof line, f)) if (strstr(line, needle)) n++;
    fclose(f); return n;
}
static const char *msg_txt(const char *key) { NhMsgEntry *e = nh_msg_by_key(NULL, key, NULL, NULL); return e ? e->b : ""; }
/* v51: Sprechfenster der Stand-Demo (Laden) nachgebaut */
static int cap_n, cap_close_n, cap_del_n, win_closed; static char cap_key[32]; static uint8_t fake_win[0x200];
static void f_cap_frame(const char *k, const char *c, const char *m, int a, int b, int t) {
    (void)c; (void)m; (void)a; (void)b; (void)t; cap_n++; snprintf(cap_key, sizeof cap_key, "%s", k); }
static void f_cap_show(const char *k, int d) { (void)k; (void)d; }
static void f_cap_close(void) { cap_close_n++; }
static void f_cap_del(void) { cap_del_n++; }
static char f_win_closed(void *w) { return w == fake_win && win_closed; }
#define CHK(f, c) do { if (!(c)) { printf("  Bedingung falsch (Zeile %d): %s\n", __LINE__, #c); (f) = 0; } } while (0)
static uint8_t fake_sm[0x300], fake_inst[0x200]; static int clear_n;
static void *f_sm(void) { return fake_sm; }
static void f_clear(void) { clear_n++; nb_created = 0; }
static int castfind_ok = 1; /* v49: Figur vom Skript schon angelegt? */
static void *f_castfind(void *s, const char *n) { if (op_idx(n) >= 0) return op_created[op_idx(n)] ? s : NULL; /* v88 */ if (!strcmp(n, "2kks")) return nb_created ? s : NULL; return castfind_ok ? s : NULL; }
/* v54: Kampf-Anforderung nachgebaut (battleParam, Vorlage -> advBtlSelParam, Plaetze, Szenen-Auftrag 0x15c) */
static int bp_lookup_n, bp_fail, bp_param_n, bp_param_fail, bp_missions = -1, slot_n, inst_free_n, sc_lock_n, sc_unlock_n;
static int req_clear_n, req_alloc_n, req_ctor_n, req_param_n, req_id = -1, sparam_n, sc_index_ret = -1;
static char bp_name[64]; static void *inst_player, *req_prm, *req_obj;
static uint8_t bp_entry[0x100]; static const char bp_m1[] = "MISSION_A", bp_m2[] = "MISSION_B", bp_m3[] = "";
static struct { uint8_t *team; int k, chara, zero, a20, costume, a28, a08; } slot_call[8];
static void *f_bp_lookup(void *bp, const char *n) { (void)bp; bp_lookup_n++; snprintf(bp_name, sizeof bp_name, "%s", n); return bp_fail ? NULL : bp_entry; }
static uint8_t f_bp_to_param(const char *n, int missions) {
    (void)n; bp_param_n++; bp_missions = missions;
    uint8_t *p = g_nh_param[1];
    if (bp_param_fail || !p) return 0;
    *(int32_t *)p = 99; *(uint32_t *)(p + 0x590) = 0x11223344u; *(int32_t *)(p + 0x594) = 1; *(int32_t *)(p + 0x5a4) = 4;
    for (int t = 0; t < 2; t++)
        for (int k = 0; k < 3; k++) {
            uint8_t *sl = p + (t ? 0x340 : 0xF0) + k * 0x70;
            *(int32_t *)sl = t ? 77 : 66; *(int32_t *)(sl + 0x20) = 10 * t + k;
            *(int32_t *)(sl + 0x28) = t ? 35 : -1; *(int32_t *)(sl + 0x08) = 100 + 10 * t + k;
        }
    return 1;
}
static void f_slot(uint8_t *team, int k, int chara, int zero, int a20, int costume, int a28, int a08) {
    if (slot_n < 8) {
        slot_call[slot_n].team = team; slot_call[slot_n].k = k; slot_call[slot_n].chara = chara; slot_call[slot_n].zero = zero;
        slot_call[slot_n].a20 = a20; slot_call[slot_n].costume = costume; slot_call[slot_n].a28 = a28; slot_call[slot_n].a08 = a08;
    }
    slot_n++;
    uint8_t *sl = team + k * 0x70;
    *(int32_t *)sl = chara; *(int32_t *)(sl + 4) = costume; *(int32_t *)(sl + 0x20) = a20; *(int32_t *)(sl + 0x28) = a28;
    *(int32_t *)(sl + 0x08) = a08;
}
static int slot_is(int n, uint8_t *team, int k, int chara, int a20, int costume, int a28, int a08) {
    return slot_call[n].team == team && slot_call[n].k == k && slot_call[n].chara == chara && slot_call[n].zero == 0 &&
           slot_call[n].a20 == a20 && slot_call[n].costume == costume && slot_call[n].a28 == a28 && slot_call[n].a08 == a08;
}
static void f_inst_free(void *pl) { inst_free_n++; inst_player = pl; }
static void f_sc_lock(void *m) { (void)m; sc_lock_n++; }
static void f_sc_unlock(void *m) { (void)m; sc_unlock_n++; }
static void *sc_vt[4] = {NULL, (void *)f_sc_lock, (void *)f_sc_unlock, NULL};
static void f_req_clear(void *m) { (void)m; req_clear_n++; }
static void *f_req_alloc(size_t n, void *a, int b, const char *f, int l) { (void)a; (void)b; (void)f; (void)l; req_alloc_n++; return calloc(1, n); }
static void f_req_ctor(void *r) { req_ctor_n++; req_obj = r; }
static void f_req_param(void *r, int id, void *prm, int x) { (void)x; req_param_n += r == req_obj; req_id = id; req_prm = prm; }
static int f_scene_index(void *m, int id) { (void)m; (void)id; return sc_index_ret; }
static void f_sparam_ctor(uint8_t *p) { sparam_n++; *(uint64_t *)p = 0x1111; *(int32_t *)(p + 0x18) = 7; }
/* v75c: Karten-Ansicht (ccUiFlashNetCard) */
static uint8_t nc_card[0x400], nc_stats[0x68]; static void *nc_vt[8]; static int nc_setup, nc_upd, nc_input = -1, nc_own;
int nc_fl_ok; static int nc_fl_req;
static void *f_nc_fl_new(const char *n) { (void)n; static uint8_t fl[64]; return fl; }
static void f_nc_fl_req(void *l, const char *p, int x) { (void)l; (void)x; nc_fl_req += strstr(p, "net_card.swf") || strstr(p, "net_rank.swf") ? 1 : 0; }
static int f_nc_fl_ok(void *l, const char *p) { (void)l; (void)p; return nc_fl_ok; }
static void f_nc_setup(uint8_t *c) { nc_setup++; if (!*(int32_t *)(c + 0x268)) { *(int32_t *)(c + 0x268) = 1; *(void **)(c + 0x2d8) = nc_fl_ok ? c : NULL; } }
static void f_nc_upd(uint8_t *c) { (void)c; nc_upd++; }
static int nc_get_early; extern int nc_fl_ok;
static uint8_t *f_nc_get(void *net) {
    if (!*(void **)((uint8_t *)net + 0x182d20)) {
        *(void ***)nc_card = nc_vt; nc_vt[4] = (void *)f_nc_setup; nc_vt[6] = (void *)f_nc_upd;
        *(void **)((uint8_t *)net + 0x182d20) = nc_card;
        nc_get_early += !nc_fl_ok; ((void (*)(uint8_t *))nc_vt[4])(nc_card);
    }
    return nc_card;
}
static void f_nc_own(uint8_t *c) { (void)c; nc_own++; }
static int nc_open; static void f_nc_open(uint8_t *c, int net) { nc_open += net == 0; *(int32_t *)(c + 0x288) = 1; *(int32_t *)(c + 0x274) = 1; }
static void f_nc_input(uint8_t *c, int on) { (void)c; nc_input = on; }
static uint8_t fake_net[0x183400];
static uint8_t nc_rank[0x40], nc_ld_mem[0x40]; static int nc_ld_ready, nc_ld_add, nc_rank_load;
static void *f_nc_alloc(size_t n, const char *f, int l) { (void)n; (void)f; (void)l; return nc_ld_mem; }
static void f_nc_ldctor(void *l) { (void)l; }
static void f_nc_ldadd(void *l, const char *p) { (void)l; nc_ld_add += strcmp(p, "data/network/NetRankParam.xfbin") == 0; }
static int f_nc_ldready(void *l) { (void)l; return nc_ld_ready; }
static void f_nc_rankload(uint8_t *t) { nc_rank_load++; *(uint32_t *)(t + 0x20) = 30; } static uint8_t *nc_mem; static int net_created;
static void f_net_create(void) { net_created++; *(void **)(nc_mem + 0x21c29c0) = fake_net; }
static int f_nc_ended(uint8_t *c) { return *(int32_t *)(c + 0x288) == 0; }
static void put_jmp(uint8_t *at, void *fn) { at[0]=0x48; at[1]=0xb8; memcpy(at+2,&fn,8); at[10]=0xff; at[11]=0xe0; }
/* v88: nachgebautes Steam (flache API) */
#define FS_ME 0x1100001000000001ull
static uint8_t fs_iface[6][8];
static int fs_list_n, fs_list_members[4], fs_list_limit = 100, fs_done_after, fs_polls, fs_create_ok = 1, fs_join_resp = 1;
static uint64_t fs_list_ids[4] = {0x1860000000000a01ull, 0x1860000000000a02ull, 0x1860000000000a03ull, 0x1860000000000a04ull};
static uint64_t fs_last_call, fs_joined, fs_created_lobby = 0x1860000000000b01ull, fs_left;
static int fs_cb_expected, fs_create_n, fs_join_n, fs_list_req_n, fs_filter_ok;
static uint64_t fs_members[8]; static int fs_nmembers;
static char fs_lobby_data[256], fs_rp[64];
static int fs_friends; static uint64_t fs_friend_id = 0x1100001000000077ull; static char fs_friend_rp[32];
static int fs_send_n, fs_accept_n, fs_close_n, fs_release_n; static uint8_t fs_last_pkt[64]; static uint64_t fs_last_to;
typedef struct { void *data; int size; uint32_t conn; uint64_t from; uint8_t pad[160]; } FsMsg;
static FsMsg fs_q[8]; static uint8_t fs_q_data[8][64]; static int fs_qn;
static void *fs_get0(void) { return fs_iface[0]; } static void *fs_get1(void) { return fs_iface[1]; }
static void *fs_get2(void) { return fs_iface[2]; } static void *fs_get3(void) { return fs_iface[3]; }
static void *fs_get4(void) { return fs_iface[4]; } static void *fs_get5(void) { return fs_iface[5]; }
static uint64_t fs_reqlist(void *m) { (void)m; fs_list_req_n++; fs_polls = 0; return fs_last_call = 0x501; }
static void fs_strfilter(void *m, const char *k, const char *v, int c) { (void)m; fs_filter_ok += !strcmp(k, "nh_hub") && !strcmp(v, OP_PROTO) && c == 0; }
static void fs_distfilter(void *m, int d) { (void)m; (void)d; }
static void fs_cntfilter(void *m, int d) { (void)m; (void)d; }
static uint64_t fs_bylobby(void *m, int i) { (void)m; return i < 4 ? fs_list_ids[i] : 0; }
static uint64_t fs_create(void *m, int t, int mx) { (void)m; fs_create_n += t == 2 && mx == OP_MAX; fs_polls = 0; return fs_last_call = 0x513; }
static uint64_t fs_join(void *m, uint64_t l) { (void)m; fs_join_n++; fs_joined = l; fs_polls = 0; return fs_last_call = 0x504; }
static void fs_leave(void *m, uint64_t l) { (void)m; fs_left = l; }
static bool fs_setdata(void *m, uint64_t l, const char *k, const char *v) { (void)m; (void)l;
    if (strlen(fs_lobby_data) + strlen(k) + strlen(v) + 3 < sizeof fs_lobby_data) { strcat(fs_lobby_data, k); strcat(fs_lobby_data, "="); strcat(fs_lobby_data, v); strcat(fs_lobby_data, ";"); } return true; }
static const char *fs_getdata(void *m, uint64_t l, const char *k) { (void)m; (void)l; return !strcmp(k, "nh_srv") ? "1" : ""; }
static int fs_nmem(void *m, uint64_t l) { (void)m;
    for (int i = 0; i < 4; i++) if (l == fs_list_ids[i]) return fs_list_members[i];
    return fs_nmembers; }
static uint64_t fs_member(void *m, uint64_t l, int i) { (void)m; (void)l; return i < fs_nmembers ? fs_members[i] : 0; }
static int fs_limit(void *m, uint64_t l) { (void)m; (void)l; return fs_list_limit; }
static bool fs_isdone(void *u, uint64_t c, bool *f) { (void)u; (void)c; *f = false; return ++fs_polls > fs_done_after; }
static bool fs_result(void *u, uint64_t c, void *buf, int size, int cb, bool *f) { (void)u; *f = false; fs_cb_expected = cb;
    if (c == 0x501 && cb == 510 && size == 4) { *(uint32_t *)buf = (uint32_t)fs_list_n; return true; }
    if (c == 0x513 && cb == 513 && size == 16) { *(int32_t *)buf = fs_create_ok ? 1 : 2; *(uint64_t *)((uint8_t *)buf + 8) = fs_created_lobby; return true; }
    if (c == 0x504 && cb == 504 && size == 24) { *(uint64_t *)buf = fs_joined; *(uint32_t *)((uint8_t *)buf + 16) = (uint32_t)fs_join_resp; return true; }
    *f = true; return false; }
static const char *fs_fname(void *fr, uint64_t id) { (void)fr; return id == 0x1100001000000002ull ? "Lightning" : id == fs_friend_id ? "Freund" : "[unknown]"; }
static bool fs_setrp(void *fr, const char *k, const char *v) { (void)fr; if (!strcmp(k, "nh_hub")) snprintf(fs_rp, sizeof fs_rp, "%s", v ? v : ""); return true; }
static const char *fs_getrp(void *fr, uint64_t id, const char *k) { (void)fr; return id == fs_friend_id && !strcmp(k, "nh_hub") ? fs_friend_rp : ""; }
static int fs_fcount(void *fr, int fl) { (void)fr; return fl == 4 ? fs_friends : 0; }
static uint64_t fs_fbyidx(void *fr, int i, int fl) { (void)fr; (void)i; (void)fl; return fs_friend_id; }
static uint64_t fs_steamid(void *u) { (void)u; return FS_ME; }
static void fs_identset(OpIdent *id, uint64_t s) { memcpy(id->b, &s, 8); }
static uint64_t fs_identget(const void *id) { uint64_t s; memcpy(&s, id, 8); return s; }
static int fs_send(void *n, const OpIdent *id, const void *d, uint32_t len, int fl, int ch) { (void)n; (void)fl;
    if (ch == OP_CH && len <= sizeof fs_last_pkt) { fs_send_n++; memcpy(fs_last_pkt, d, len); fs_last_to = fs_identget(id); } return 1; }
static int fs_recv(void *n, int ch, void **out, int mx) { (void)n; if (ch != OP_CH) return 0;
    int k = 0; for (; k < fs_qn && k < mx; k++) out[k] = &fs_q[k]; fs_qn = 0; return k; }
static bool fs_accept(void *n, const OpIdent *id) { (void)n; (void)id; fs_accept_n++; return false; }
static bool fs_close(void *n, const OpIdent *id) { (void)n; (void)id; fs_close_n++; return true; }
static void fs_release(void *m) { (void)m; fs_release_n++; }
static void fs_relay(void *n) { (void)n; }
static void fs_queue(uint64_t from, const OpPos *m) {
    FsMsg *q = &fs_q[fs_qn]; memcpy(fs_q_data[fs_qn], m, sizeof *m);
    q->data = fs_q_data[fs_qn]; q->size = sizeof *m; q->from = from; fs_qn++; }
static FARPROC fs_resolve(const char *n) {
    static const struct { const char *n; void *f; } T[] = {
        {"SteamAPI_SteamMatchmaking_v009", fs_get0}, {"SteamAPI_SteamUtils_v010", fs_get1}, {"SteamAPI_SteamFriends_v017", fs_get2},
        {"SteamAPI_SteamUser_v023", fs_get3}, {"SteamAPI_SteamNetworkingMessages_SteamAPI_v002", fs_get4},
        {"SteamAPI_SteamNetworkingUtils_SteamAPI_v004", fs_get5},
        {"SteamAPI_ISteamMatchmaking_RequestLobbyList", fs_reqlist}, {"SteamAPI_ISteamMatchmaking_AddRequestLobbyListStringFilter", fs_strfilter},
        {"SteamAPI_ISteamMatchmaking_AddRequestLobbyListDistanceFilter", fs_distfilter},
        {"SteamAPI_ISteamMatchmaking_AddRequestLobbyListResultCountFilter", fs_cntfilter},
        {"SteamAPI_ISteamMatchmaking_GetLobbyByIndex", fs_bylobby}, {"SteamAPI_ISteamMatchmaking_CreateLobby", fs_create},
        {"SteamAPI_ISteamMatchmaking_JoinLobby", fs_join}, {"SteamAPI_ISteamMatchmaking_LeaveLobby", fs_leave},
        {"SteamAPI_ISteamMatchmaking_SetLobbyData", fs_setdata}, {"SteamAPI_ISteamMatchmaking_GetLobbyData", fs_getdata},
        {"SteamAPI_ISteamMatchmaking_GetNumLobbyMembers", fs_nmem}, {"SteamAPI_ISteamMatchmaking_GetLobbyMemberByIndex", fs_member},
        {"SteamAPI_ISteamMatchmaking_GetLobbyMemberLimit", fs_limit}, {"SteamAPI_ISteamUtils_IsAPICallCompleted", fs_isdone},
        {"SteamAPI_ISteamUtils_GetAPICallResult", fs_result}, {"SteamAPI_ISteamFriends_GetFriendPersonaName", fs_fname},
        {"SteamAPI_ISteamFriends_SetRichPresence", fs_setrp}, {"SteamAPI_ISteamFriends_GetFriendRichPresence", fs_getrp},
        {"SteamAPI_ISteamFriends_GetFriendCount", fs_fcount}, {"SteamAPI_ISteamFriends_GetFriendByIndex", fs_fbyidx},
        {"SteamAPI_ISteamUser_GetSteamID", fs_steamid}, {"SteamAPI_ISteamNetworkingMessages_SendMessageToUser", fs_send},
        {"SteamAPI_ISteamNetworkingMessages_ReceiveMessagesOnChannel", fs_recv},
        {"SteamAPI_ISteamNetworkingMessages_AcceptSessionWithUser", fs_accept},
        {"SteamAPI_ISteamNetworkingMessages_CloseSessionWithUser", fs_close},
        {"SteamAPI_SteamNetworkingIdentity_SetSteamID64", fs_identset}, {"SteamAPI_SteamNetworkingIdentity_GetSteamID64", fs_identget},
        {"SteamAPI_SteamNetworkingMessage_t_Release", fs_release}, {"SteamAPI_ISteamNetworkingUtils_InitRelayNetworkAccess", fs_relay}};
    for (size_t i = 0; i < sizeof T / sizeof T[0]; i++) if (!strcmp(T[i].n, n)) return (FARPROC)T[i].f;
    return NULL;
}
static int op_run(int frames, int konoha) { for (int i = 0; i < frames; i++) op_step(1, konoha); return g_onl.st; }
static int count_lines(const char *needle) {
    FILE *f = fopen("ninjaheroes_save.txt", "r"); char line[256]; int n = 0;
    if (!f) return 0;
    while (fgets(line, sizeof line, f)) if (strstr(line, needle)) n++;
    fclose(f); return n;
}
static int last_mode;
/* v27 Abfrage-Fenster nachgebaut */
static int dlg_ctor, dlg_open, dlg_close, dlg_free, ui_closed = 1, bg_done = 1; static char dlg_msg[64];
static void f_dlg_free(void *d, int f) { (void)d; dlg_free += f == 1; }
static void *dlg_vt[1] = {(void *)f_dlg_free};
static void f_dlg_ctor(void *d, const char *n, int f) { (void)n; (void)f; dlg_ctor++; *(void **)d = dlg_vt; }
static void f_dlg_msg(void *d, const char *k, int f) { (void)d; (void)f; strcpy(dlg_msg, k); }
static void f_dlg_nop2(void *d, int x) { (void)d; (void)x; }
static void f_dlg_nop1(void *d) { (void)d; }
static void f_dlg_open(void *d) { dlg_open++; *(int *)((uint8_t *)d + 0x1d4) = 0; }
static void f_dlg_close(void *d) { (void)d; dlg_close++; }
static int f_ui_closed(void *u) { (void)u; return ui_closed; }
static int f_bg_done(void *b) { (void)b; return bg_done; }
static uint8_t menu[0x200], menu_ui[0x40];
static void decide(void) { *(int *)(menu + 0x54) = 0; ((Fn)(g_base + RVA_MENU_DECIDE))((long long)menu, 0, 0, 0); }
static uint8_t sm[0x100], scene[0x200], cb[0x40], bg[0x200];
static void flash(int id, int value) {
    static uint8_t args[0x40], val[0x40];
    *(uint64_t *)(args + 0x30) = (uint64_t)id; *(uint8_t **)(args + 0x20) = val; *(int *)(val + 0x20) = value;
    nh_flash_callback(cb, args, NULL, g_base);
    if (id == 1) printf("  Flash SetSelectMode %d -> EXE bekommt %d\n", value, *(int *)(val + 0x20));
    last_mode = *(int *)(val + 0x20);
}
static long long onenter(int type, int prev, int decided) {
    static uint8_t param[0x20];
    memset(param, 0, sizeof param);
    *(int *)(param + 8) = type; *(int *)(param + 0xc) = prev; *(int *)(param + 0x18) = decided;
    onenter_ran = 0;
    return ((Fn)(g_base + RVA_BMS_ONENTER))((long long)scene, (long long)param, 0, 0);
}
int main(void) {
    g_log = stdout;
    remove("ninjaheroes_save.txt");
    uint8_t *mem = VirtualAlloc(NULL, 0x23400000, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE);
    if (!mem) { printf("kein Speicher\n"); return 1; }
    g_base = mem; g_tramp = mem + 0x10000;
    /* PUSH 0x109e840: Original-Prolog + "return edx" */
    uint8_t push_fn[] = {0x48,0x89,0x5c,0x24,0x10, 0x48,0x89,0xd0, 0xc3};
    memcpy(mem + RVA_SCENE_CHANGE, push_fn, sizeof push_fn);
    /* 0x3 Betreten: Original-Prolog + "onenter_ran = 1; ret" */
    uint8_t *p = mem + RVA_BMS_ONENTER; volatile int *ranp = &onenter_ran;
    memcpy(p, ORIG_BMS_ONENTER, 5); p += 5;
    *p++ = 0x48; *p++ = 0xb8; memcpy(p, &ranp, 8); p += 8;          /* mov rax, &onenter_ran */
    *p++ = 0xc7; *p++ = 0x00; *p++ = 1; *p++ = 0; *p++ = 0; *p++ = 0; /* mov dword [rax], 1 */
    *p++ = 0xc3;
    /* Load-Steuerung: Original-Prolog + mov eax,[rcx+0x7c]; ret */
    p = mem + RVA_BMS_LOAD_CTRL;
    memcpy(p, ORIG_BMS_LOAD_CTRL, 5); p += 5;
    *p++ = 0x8b; *p++ = 0x41; *p++ = 0x7c; *p++ = 0xc3;
    memcpy(mem + RVA_BMS_HEADER, ORIG_BMS_HEADER, 5);
    memcpy(mem + RVA_BMS_HEADER_CONT, "\x48\x8b\x0d", 3);
    memcpy(mem + RVA_BMS_HEADER_SKIP, "\x48\x8b\x07", 3);
    /* Hintergrund-Stelle: Original-Bytes fuer die Pruefung */
    memcpy(mem + RVA_BMS_BGSWITCH, ORIG_BMS_BGSWITCH, 7);
    memcpy(mem + RVA_BMS_BGSWITCH_CONT, "\x83\xb9\x58\x01\x00\x00\x02", 7);
    memcpy(mem + RVA_BMS_BGSWITCH_SKIP, "\x48\x8b\x83\x28\x01\x00\x00", 7);
    *(uint8_t **)(mem + RVA_BG_MGR_PTR) = bg;
    /* Spiel-Funktionen */
    put_jmp(mem + RVA_PROP_LOOKUP, (void *)f_lookup); put_jmp(mem + RVA_GAME_ALLOC, (void *)f_alloc);
    put_jmp(mem + RVA_PARAM_CTOR, (void *)f_ctor);   put_jmp(mem + RVA_PROP_INSERT, (void *)f_insert);
    put_jmp(mem + RVA_PROP_REMOVE, (void *)f_remove); put_jmp(mem + RVA_NAME_HASH, (void *)f_hash);
    put_jmp(mem + RVA_SCENE_IN_STACK, (void *)f_in_stack);
    put_jmp(mem + RVA_NUCC_OBJ_INIT, (void *)f_nobj); put_jmp(mem + RVA_STRING_ASSIGN, (void *)f_assign);
    put_jmp(mem + RVA_PROP_INSERT_STRING, (void *)f_ins_str);
    fake_adv = calloc(1, 0x22000);
    put_jmp(mem + RVA_ADV_MGR_GET, (void *)f_adv); put_jmp(mem + RVA_ADV_SUBMGR_CREATE1, (void *)f_sub1);
    put_jmp(mem + RVA_ADV_SUBMGR_CREATE2, (void *)f_sub2);
    *(uint8_t **)(mem + 0x21d7490) = fake_gm; *(void **)(fake_gm + 0x228) = fake_gm; *(void **)(fake_gm + 0x230) = fake_db;
    put_jmp(mem + 0x518150, (void *)f_post); put_jmp(mem + 0x56e950, (void *)f_post); put_jmp(mem + 0x579620, (void *)f_post);
    put_jmp(mem + 0x579600, (void *)f_post); put_jmp(mem + 0x5756f0, (void *)f_post); put_jmp(mem + 0x56e980, (void *)f_lookup_demo);
    put_jmp(mem + RVA_ADV_LOAD_MOVIE, (void *)f_advload); put_jmp(mem + RVA_ADV_LOAD_STA, (void *)f_advload);
    put_jmp(mem + RVA_ADV_LOAD_COMMON, (void *)f_advload); put_jmp(mem + RVA_LOADER_READY, (void *)f_ready);
    { uint8_t *q = mem + RVA_BMS_UPDATE; memcpy(q, ORIG_BMS_UPDATE, 6); memcpy(q + 6, "\x48\x83\xc4\x20\x5b\xc3", 6); }
    put_jmp(mem + 0x7213e0, (void *)f_model); put_jmp(mem + 0x722110, (void *)f_model);
    { uint8_t *q = mem + RVA_DEMO_UPDATE; memcpy(q, ORIG_DEMO_UPDATE, 5); q[5] = 0xc3; } put_jmp(mem + RVA_SCENE_BACK, (void *)f_back);
    *(void **)(mem + RVA_PROP_STORE) = mem;
    *(uint8_t **)(bg_node + 8) = bg_ref; *(uint8_t **)(bg_ref + 0x10) = bg_obj;
    static uint8_t loadui[0x40]; *(void **)(mem + RVA_LOADING_UI_PTR) = loadui;
    put_jmp(mem + RVA_LOADING_START, (void *)f_load); put_jmp(mem + RVA_LOADING_ACTIVE, (void *)f_load_active);
    put_jmp(mem + RVA_BG_PREPARE, (void *)f_bg_prep); put_jmp(mem + RVA_BG_SET_VISIBLE, (void *)f_bg_vis);
    static uint8_t scmgr[0x100]; *(void **)(mem + RVA_SCENE_MGR_PTR) = scmgr;
    static uint8_t mgr[0x100];
    *(const char **)ent[0] = "1nrt00"; *(int *)(ent[0] + 8) = 5; *(int *)(ent[0] + 0xc) = 1;
    *(const char **)ent[1] = "2gar00"; *(int *)(ent[1] + 8) = 3; *(int *)(ent[1] + 0xc) = 2;
    *(const char **)ent[2] = "1zbz00"; *(int *)(ent[2] + 8) = 5; *(int *)(ent[2] + 0xc) = 16;
    vec[0] = ent[0]; vec[1] = ent[1]; vec[2] = ent[2]; uint8_t **b = vec, **e = vec + 3;
    memcpy(mgr + 0x30, &b, 8); memcpy(mgr + 0x38, &e, 8); memcpy(mgr + 0x40, &e, 8);
    *(uint8_t **)(mem + RVA_SELPARAM_MGR) = mgr;

    int ok = 1, t;
    /* Haken wie in apply_patches */
    ok &= patch_bms_keep_bg();
    ok &= hook_prefix_ex(RVA_BMS_ONENTER, ORIG_BMS_ONENTER, 5, (void *)nh_bms_onenter, HOOK_SKIP, "T 0x3 Betreten");
    ok &= hook_prefix_ex(RVA_BMS_LOAD_CTRL, ORIG_BMS_LOAD_CTRL, 5, (void *)nh_bms_load_ctrl, HOOK_SKIP, "T Load-Steuerung");
    {   /* Hauptmenue Decide: Original = Prolog, dann FadeOut setzen (mov dword [rcx+0x54], 0x1c) */
        uint8_t *q = mem + RVA_MENU_DECIDE;
        memcpy(q, ORIG_MENU_DECIDE, 6); memcpy(q + 6, "\x48\x83\xc4\x20\x5b\xc7\x41\x54\x1c\x00\x00\x00\xc3", 13);
        put_jmp(mem + RVA_DLG_CTOR, (void *)f_dlg_ctor); put_jmp(mem + RVA_DLG_SET_MSG, (void *)f_dlg_msg);
        put_jmp(mem + RVA_DLG_812CD0, (void *)f_dlg_nop2); put_jmp(mem + RVA_DLG_8114D0, (void *)f_dlg_nop1);
        put_jmp(mem + RVA_DLG_810D90, (void *)f_dlg_nop2); put_jmp(mem + RVA_DLG_8118A0, (void *)f_dlg_nop1);
        put_jmp(mem + RVA_DLG_OPEN, (void *)f_dlg_open); put_jmp(mem + RVA_DLG_CLOSE, (void *)f_dlg_close);
        put_jmp(mem + RVA_MENU_UI_CLOSED, (void *)f_ui_closed); put_jmp(mem + RVA_BG_ANIM_DONE, (void *)f_bg_done);
        *(uint8_t **)(menu + 0x90) = menu_ui;
        ok &= hook_prefix_ex(RVA_MENU_DECIDE, ORIG_MENU_DECIDE, 6, (void *)nh_menu_decide, HOOK_SKIP, "T Decide");
    }
    ok &= patch_bms_no_header();
    memcpy(mem + RVA_BMS_HEADER_CONT, "\x89\xd0\xc3", 3);              /* mov eax, edx; ret -> 0x16 = Kopf wird angelegt */
    memcpy(mem + RVA_BMS_HEADER_SKIP, "\xb8\x03\x00\x00\x00\xc3", 6); /* mov eax, 3; ret -> uebersprungen */
    ok &= hook_prefix_ex(RVA_SCENE_CHANGE, ORIG_SCENE_5, 5, (void *)nh_scene_change, HOOK_REWRITE_EDX, "T PUSH");
    ok &= hook_prefix(RVA_DEMO_UPDATE, ORIG_DEMO_UPDATE, 5, (void *)nh_demo_update, "T 0x14a Update");
    ok &= hook_prefix(RVA_BMS_UPDATE, ORIG_BMS_UPDATE, 6, (void *)nh_bms_update, "T 0x3 Update");
    /* zum Ausfuehren der Hintergrund-Stelle: Fortsetzungen nach dem Patchen durch Rueckgabe-Stummel ersetzen */
    memcpy(mem + RVA_BMS_BGSWITCH_CONT, "\x48\x89\xc8\xc3", 4);       /* mov rax, rcx; ret -> bg-Zeiger */
    memcpy(mem + RVA_BMS_BGSWITCH_SKIP, "\xb8\x02\x00\x00\x00\xc3", 6); /* mov eax, 2; ret -> uebersprungen */
    Fn bgsite = (Fn)(mem + RVA_BMS_BGSWITCH);
    printf("Haken installiert: %d\n", ok);

    printf("--- 0. Eigene Texte (v44): HOOK_RET-Haken auf nachgebauten Nachrichten-Suchen\n");
    {
        int f = 1;
        nh_msg_init();
        uint8_t *q = mem + RVA_MSG_BY_KEY;                          /* Original: Prolog, dann "nicht gefunden" */
        memcpy(q, ORIG_MSG_BY_KEY, 6); memcpy(q + 6, "\x48\x83\xc4\x20\x5b\x31\xc0\xc3", 8);
        q = mem + RVA_MSG_BY_CRC;                                   /* Original: mov rcx,[rcx+0x18]; mov r10d,edx; xor eax,eax; ret */
        memcpy(q, ORIG_MSG_BY_CRC, 7); memcpy(q + 7, "\x31\xc0\xc3", 3);
        CHK(f, hook_prefix_ex(RVA_MSG_BY_KEY, ORIG_MSG_BY_KEY, 6, (void *)nh_msg_by_key, HOOK_RET, "T Texte Schluessel"));
        CHK(f, hook_prefix_ex(RVA_MSG_BY_CRC, ORIG_MSG_BY_CRC, 7, (void *)nh_msg_by_crc, HOOK_RET, "T Texte CRC"));
        static uint8_t fmgr[0x40];
        typedef NhMsgEntry *(*KeyFn)(void *, const char *);
        typedef NhMsgEntry *(*CrcFn)(void *, uint32_t);
        KeyFn byk = (KeyFn)(mem + RVA_MSG_BY_KEY); CrcFn byc = (CrcFn)(mem + RVA_MSG_BY_CRC);
        CHK(f, byk(fmgr, "eventcheck_000") == NULL && byc(fmgr, nh_key_crc("eventcheck_000")) == NULL); /* ausserhalb: nativ */
        nh_msg_scope(NH_MSG_START);
        NhMsgEntry *e1 = byk(fmgr, "eventcheck_000"), *e2 = byc(fmgr, nh_key_crc("collection_000"));
        CHK(f, e1 && !strcmp(e1->b, "Ninjas") && !strcmp(e1->a, "") && e2 && !strcmp(e2->b, "Team-Formation"));
        CHK(f, !strcmp(msg_txt("advStartMenu_015"), "Ausr\303\274stung") && !strcmp(msg_txt("tutorial_check_012"), "R\303\274ste deine Ninjas mit Ausr\303\274stung aus.")); /* v84 */
        CHK(f, byk(fmgr, "item_list_000") == NULL && byk(fmgr, "MSG_Yes") == NULL && byc(fmgr, 0x1234) == NULL);
        CHK(f, nh_key_crc("eventcheck_000") == 0x2668e049u && nh_key_crc("advMainMenu_007") == 0xa47539aeu); /* wie Spiel-Datei */
        nh_msg_scope(NH_MSG_ASK);
        CHK(f, !strcmp(msg_txt("MSG_Yes"), "Neues Spiel") && !strcmp(msg_txt("MSG_No"), "Fortfahren") && byk(fmgr, "eventcheck_000") == NULL);
        CHK(f, !strcmp(msg_txt("advMainMenu_007"), "Wie m\303\266chtest du Ninja Heroes spielen?"));
        nh_msg_scope(NH_MSG_ASK2);
        CHK(f, strstr(msg_txt("advMainMenu_007"), "wirklich von vorn") && byk(fmgr, "MSG_Yes") == NULL);
        nh_msg_scope(0);
        CHK(f, byk(fmgr, "MSG_Yes") == NULL);
        printf("  Texte: %d\n", f); ok &= f;
    }

    printf("--- 1. Normaler Freier Kampf (darf nicht beeinflusst werden)\n");
    flash(1, 2);
    t = g_nh_stage == NH_OFF && ((Fn)(mem + RVA_SCENE_CHANGE))(0, 3, 0, 0) == 3;
    onenter(1, 7, 0); t &= onenter_ran == 1;
    t &= bgsite(0, 0, 0, 0) == (long long)bg;
    memset(sm, 0, sizeof sm); t &= ((Fn)(mem + RVA_BMS_LOAD_CTRL))((long long)sm, 0, 0, 0) == 0 && *(int *)(sm + 0x80) == 0;
    t &= ((Fn)(mem + RVA_SCENE_CHANGE))(0, 0x175, 0, 0) == 0x175 && !g_roster_swapped;
    onenter(2, 0x175, 0); t &= onenter_ran == 1 && back_id == -1;
    printf("  Freier Kampf unveraendert: %d\n", t); ok &= t;

    *(uint64_t *)(mem + 0x17b4020) = (uint64_t)(mem + 0x17b4070); *(uint64_t *)(mem + 0x17b4028) = (uint64_t)(mem + 0x17b4088);
    printf("--- 2. Ninja Heroes, Figur bestaetigt\n");
    flash(2, 20); flash(1, 20);
    t = g_nh_stage == NH_ARMED && last_mode == 1;
    decide(); t &= *(int *)(menu + 0x54) == 0x1c && dlg_ctor == 0 && g_nh_ask_done && !g_nh_continue; /* ohne Speicherstand: keine Abfrage */
    t &= ((Fn)(mem + RVA_SCENE_CHANGE))(0, 0x175, 0, 0) == 0x175 && g_nh_stage == NH_OFF; /* fremde Szene: Ablauf abgebrochen */
    flash(1, 20);
    t &= ((Fn)(mem + RVA_SCENE_CHANGE))(0, 0x163, 0, 0) == 3 && g_nh_stage == NH_BMS && g_nh_keep_bg;
    onenter(1, 7, 0); t &= onenter_ran == 1 && g_bms_scene == scene && load_type == 4; /* erstes Betreten + Lade-Symbol */
    t &= bgsite(0, 0, 0, 0) == 2;                                                   /* Hintergrund bleibt */
    t &= ((Fn)(mem + RVA_BMS_HEADER))(0, 0, 0, 0) == 3;                              /* kein Kopf */
    memset(sm, 0, sizeof sm);
    t &= ((Fn)(mem + RVA_BMS_LOAD_CTRL))((long long)sm, 0, 0, 0) == 1 && *(int *)(sm + 0x80) == 1;
    long long r = ((Fn)(mem + RVA_SCENE_CHANGE))(0, 0x175, 0, 0);
    t &= r == 0x149 && g_roster_swapped && g_nh_stage == NH_CHARSEL && ctor_called == 2;
    diag0(scene); t &= bg_vis == 1 && bg_prep == 1;                                 /* 0x149 betreten: Hintergrund sichtbar */
    uint8_t **nb = *(uint8_t ***)(mgr + 0x30), **ne = *(uint8_t ***)(mgr + 0x38);
    t &= ne - nb == 1 && !strcmp(*(const char **)nb[0], "1nrt00") && *(int *)(nb[0] + 8) == 0; /* nur Kind, ohne Zabuza */
    *(int *)(g_nh_param[0] + 0xf0) = 46; *(int *)(g_nh_param[1] + 0xf0) = 46;    /* Spieler waehlt 1nrt */
    removed_count = 0;
    onenter(2, 0x149, 1);
    t &= onenter_ran == 0 && back_id == -1 && g_nh_stage == NH_DEMO_LOAD && loads == 3 && load_type == 1;
    ready_val = 0; ((Fn)(mem + RVA_BMS_UPDATE))((long long)scene, 0, 0, 0);
    t &= g_nh_stage == NH_DEMO_LOAD && str_inserted == 0;                           /* wartet auf Dateien */
    ready_val = 1; ((Fn)(mem + RVA_BMS_UPDATE))((long long)scene, 0, 0, 0);
    t &= g_nh_stage == NH_DEMO && g_nh_keep_bg && back_id == -1;                    /* Hub-Szene gestartet */
    t &= post_calls == 5;
    t &= sub1 == 1 && sub2 == 1;
    t &= nobj_init == 1 && str_assigned == 1 && !strcmp(str_val, NH_HUB_DEMO) && str_inserted == 1 && bg_vis == 0;
    static uint8_t demo_scene[0x200];
    g_mm_nocheck = 1;
        static uint8_t skip_d[0x30], skip_ctrl[0x320];               /* v32: Ueberspringen-Zaehler */
        { static const uint8_t b1[] = {0xff, 0x87, 0x10, 0x03, 0x00, 0x00}, b2[] = {0x48, 0x8b, 0x05, 0xe5, 0x55, 0xc6, 0x01};
          memcpy(mem + 0x5bdf2e, b1, 6); memcpy(mem + 0x571ea4, b2, 7); }
        *(uint8_t **)(fake_gm + 0x238) = skip_d; *(uint8_t **)(skip_d + 0x28) = skip_ctrl;
        *(int32_t *)(skip_ctrl + 0x310) = 99;
    put_jmp(mem + 0x72b8d0, (void *)f_mm_loader); put_jmp(mem + 0xc0fb10, (void *)f_mm_req); put_jmp(mem + 0xc0f9a0, (void *)f_mm_loaded);
    put_jmp(mem + 0x72b060, (void *)f_mm_ctor); put_jmp(mem + 0x72b870, (void *)f_mm_init); put_jmp(mem + 0xea5e70, (void *)f_mm_rel);
    put_jmp(mem + RVA_UI_SET, (void *)f_ui_set); /* v60 */
    put_jmp(mem + RVA_CHAR_ICON_NAME, (void *)f_char_icon); *(uint8_t **)(fake_gm + 0x20) = fake_cmgr; /* v63 */
    *(uint8_t **)(fake_rm + 8) = fake_rmlist; *(uint8_t **)(mem + RVA_XF_RESMGR) = fake_rm; /* v61 */
    put_jmp(mem + RVA_XF_LOAD, (void *)f_res_load); put_jmp(mem + RVA_XF_UNLOAD, (void *)f_res_unload);
    put_jmp(mem + RVA_RES_IS_LOADED, (void *)f_res_isloaded);
    g_nb_force = pool_index("2kks"); /* Ablauf-Tests mit Kakashi wie v54-v60 */
    g_nb_max = 0; /* v64: im allgemeinen Ablauf keine zufaelligen Herausforderer (eigener Abschnitt) */
    put_jmp(mem + RVA_DELETE_CAST, (void *)f_del_cast); put_jmp(mem + RVA_DELETE_ANM, (void *)f_del_anm); /* v64 */
    put_jmp(mem + 0x127c020, (void *)f_np_hash); put_jmp(mem + 0xea5d40, (void *)f_np_getobj); /* v59 */
    np_head[0x19] = 1; *(uint8_t **)(np_head + 8) = np_node;
    *(uint8_t **)np_node = np_head; *(uint8_t **)(np_node + 0x10) = np_head; np_node[0x24] = 1;
    *(uint32_t *)(np_node + 0x20) = 0x5151; *(void **)(np_node + 0x30) = np_film;
    put_jmp(mem + 0x72c5d0, (void *)f_mm_invoke); put_jmp(mem + 0x72bb50, (void *)f_mm_unload); put_jmp(mem + 0x106500, (void *)f_gv_dtor);
    put_jmp(mem + 0x732810, (void *)f_st_ctor);
    put_jmp(mem + RVA_XH_CTOR, (void *)f_xh_ctor); put_jmp(mem + RVA_XH_LOAD, (void *)f_xh_load);
    put_jmp(mem + RVA_XH_INIT, (void *)f_xh_init); put_jmp(mem + RVA_XH_TITLE, (void *)f_xh_title);
    put_jmp(mem + RVA_XH_MONEY, (void *)f_xh_money); put_jmp(mem + RVA_XH_BP, (void *)f_xh_bp); put_jmp(mem + RVA_XH_RANK, (void *)f_xh_rank); put_jmp(mem + RVA_XH_IN, (void *)f_xh_in);
    put_jmp(mem + RVA_XH_OUT, (void *)f_xh_out); put_jmp(mem + RVA_XH_RELEASE, (void *)f_xh_rel);
    put_jmp(mem + RVA_BLUR_SET, (void *)f_blur_set); put_jmp(mem + RVA_BLUR_INIT, (void *)f_blur_init);
    put_jmp(mem + RVA_BLUR_SAMP, (void *)f_blur_samp); put_jmp(mem + RVA_FX_ON, (void *)f_fx_on); /* v48 */
    *(uint8_t **)(fake_sm + 0xf0) = fake_blur; *(float *)(fake_blur + 0xcc) = 1.0f;
    put_jmp(mem + RVA_BGM_PLAY, (void *)f_bgm_play); put_jmp(mem + RVA_BGM_STOP, (void *)f_bgm_stop); /* v48 */
    put_jmp(mem + RVA_SE_CANCEL, (void *)f_se_cancel); *(void **)(mem + 0x21c8ca0) = mem; /* v83: Abbrechen-Ton */
    *(uint8_t **)(mem + RVA_BGM_MGR_PTR) = fake_bgm; *(int32_t *)(fake_bgm + 0x84) = 65; /* BGM_charasel laeuft */
    /* v54: Herausforderer - Figuren-Funktionen schon vor dem ersten Hub-Bild */
    put_jmp(mem + 0x610040, (void *)f_sm); put_jmp(mem + RVA_CAST_FIND, (void *)f_castfind); put_jmp(mem + 0x5c4df0, (void *)f_clear);
    put_jmp(mem + 0x5b9c90, (void *)f_mvcast); put_jmp(mem + 0x5b9e10, (void *)f_dircast); put_jmp(mem + 0x5bc070, (void *)f_motion);
    put_jmp(mem + RVA_CAST_CREATE_CHUNK, (void *)f_nb_create); put_jmp(mem + RVA_CAST_FOOT_FX, (void *)f_nb_foot);
    put_jmp(mem + RVA_CAST_RESET_DYN, (void *)f_nb_reset);
    put_jmp(mem + RVA_ANM_CREATE, (void *)f_anm_create); put_jmp(mem + RVA_ANM_FIND, (void *)f_anm_find); /* v56 */
    put_jmp(mem + RVA_BONE_POS, (void *)f_bone); put_jmp(mem + RVA_ANM_POS, (void *)f_anm_pos);
    put_jmp(mem + RVA_ANM_ROT, (void *)f_anm_rot);
    *(uint8_t **)(fx_icon_obj + 0x70) = fx_icon_t;
    *(void ***)fx_player = fx_vt; fx_vt[0xc90 / 8] = mem + RVA_BONE_POS;
    *(int *)(demo_scene + 0x128 + 0x50) = 0; ((Fn)(mem + RVA_DEMO_UPDATE))((long long)demo_scene, 0, 0, 0);
    *(int *)(demo_scene + 0x128 + 0x50) = 1; ((Fn)(mem + RVA_DEMO_UPDATE))((long long)demo_scene, 0, 0, 0);
    t &= back_id == -1 && g_nh_stage == NH_DEMO;                                    /* laeuft noch */
    {   /* Freilauf (v19): Spiel-Funktionen nachgebaut, Controller vorgetaeuscht */
        int i, f = 1;
        put_jmp(mem + 0x5b9c90, (void *)f_mvcast); put_jmp(mem + 0x5b9e10, (void *)f_dircast);
        put_jmp(mem + 0x5bc070, (void *)f_motion); put_jmp(mem + 0x5b8580, (void *)f_cam); put_jmp(mem + 0x5c3080, (void *)f_fade);
        put_jmp(mem + RVA_ANM_POS, (void *)f_anm_pos); put_jmp(mem + RVA_ANM_ROT, (void *)f_anm_rot); /* v45 */
        p_get_state = f_xinput;
        CHK(f, !strcmp(*(const char **)(mem + 0x17b4028), "sa70z") && !strcmp(*(const char **)(mem + 0x17b4020), "data/stage/sa70z.xfbin"));
        put_jmp(mem + 0x610040, (void *)f_sm); put_jmp(mem + 0x5c4df0, (void *)f_clear);
        *(uint8_t **)(fake_sm + 0x90) = fake_inst; *(int32_t *)(fake_sm + 0x280) = 1;
        *(uint32_t *)(fake_inst + 0x150) = nh_stage_id("STAGE_SA70A_AREA90");
        CHK(f, nh_stage_id("STAGE_SA82A_AREA01") == 1393435139u && nh_stage_id("STAGE_SA70A_AREA90") != 0);
        for (i = 0; i < 73; i++) ((Fn)(mem + RVA_DEMO_UPDATE))((long long)demo_scene, 0, 0, 0);
        CHK(f, cam_n == 0 && mv_n == 0); /* Einblenden: Skript fuehrt */
        CHK(f, bgm_stop_n == 1 && bgm_play_n == 1 && bgm_cue == NH_BGM_CUE && bgm_slot == 0 && bgm_list == 0 && bgm_fade == -1.0f);
        CHK(f, *(int32_t *)(fake_bgm + 0x84) == NH_BGM_CUE); /* v48: Musik beim Einblenden, einmal */
        /* v45: Laeufer ab Bild WK_START (Einblenden); v82: weit entfernte geloescht -> weniger Ort-Aufrufe */
        CHK(f, g_wk.frames == 73 && wk_pos_n <= g_wk.frames * NH_WALK_N && wk_pos_n >= g_wk.frames * (NH_WALK_N - g_wk.hidden) &&
               wk_posgone == 0 && g_wk.hidden > 0 && g_wk.hidden < NH_WALK_N && wk_rot_n >= NH_WALK_N - g_wk.hidden);
        CHK(f, *(int32_t *)(skip_ctrl + 0x310) == 0); /* Ueberspringen-Zaehler jedes Bild 0 */
        CHK(f, mm_req == 11 && mm_ctor == 0); /* Minimap: angefordert, wartet auf Freilauf */
        mm_ready = 1;
        ((Fn)(mem + RVA_DEMO_UPDATE))((long long)demo_scene, 0, 0, 0);
        printf("  Startkamera: Auge (%.1f, %.1f, %.1f) Ziel (%.1f, %.1f, %.1f) FOV %.0f\n", cam_v[0], cam_v[1], cam_v[2], cam_v[3], cam_v[4], cam_v[5], cam_v[6]);
        CHK(f, cam_n == 1 && fabsf(cam_v[0]) < 0.01f && fabsf(cam_v[1] - (1000 - FL_CAM_DIST)) < 0.01f && fabsf(cam_v[2] - FL_CAM_H) < 0.01f);
        CHK(f, fabsf(cam_v[3]) < 0.01f && fabsf(cam_v[4] - 1000) < 0.01f && fabsf(cam_v[5] - FL_CAM_TH) < 0.01f && cam_v[6] == 58.0f);
        CHK(f, mv_n <= 1 && (mv_n == 0 || (fabsf(mv_z) < 0.01f && mv_x == 0.0f && mv_y == 1000.0f))); /* steht, Boden z = 0 */
        CHK(f, mm_ctor - np_made == 1 && mm_init == 1 && mm_rel - np_made == 1 && mm_setup == 0); /* Film da, all_nut noch nicht */
        mm_root = 1; ((Fn)(mem + RVA_DEMO_UPDATE))((long long)demo_scene, 0, 0, 0);
        printf("  Minimap-Aufrufe: %s Spieler (%.0f, %.0f) Pfeil %.0f\n", mm_calls, mm_x, mm_y, mm_rot);
        CHK(f, !strcmp(mm_calls, "SetStageLtPos;SetStageLt2RbLength;SetXRightVector;SetYDownVector;RequestLoadMiniMapmap_sa70a;"));
        CHK(f, mm_x == 0.0f && mm_y == 1000.0f && mm_rot == 0.0f);
        {   /* Startmenue (v31): Start oeffnet, Figur steht, Auswahl schliesst */
            float y0 = mv_y; int k;
            CHK(f, xh_ctor == 1 && xh_load == 1 && xh_calls[0] == 0 && blur_on_n == 0); /* Kopfzeile angelegt, noch nicht gezeigt */
            pad_btn = 0x10; ((Fn)(mem + RVA_DEMO_UPDATE))((long long)demo_scene, 0, 0, 0);
            CHK(f, st_init == 1 && g_st.obj != NULL);
            CHK(f, strstr(mm_calls, "RequestClose;") && !strstr(mm_calls, "RequestOpen;") && g_mm.closed); /* v46 */
            CHK(f, g_msg_scope == NH_MSG_START && !strcmp(msg_txt("eventcheck_000"), "Ninjas"));  /* Menuetexte */
            CHK(f, !strncmp(xh_calls, "Init1;Title4;Money", 18) && strstr(xh_calls, ",0;In;") && !strstr(xh_calls, "Out")); /* wie Storm 4 */
            { char kb[64]; snprintf(kb, sizeof kb, "In;BP%d,0;Rank%d,0;", g_kp, nb_rank_of_kp(g_kp)); CHK(f, strstr(xh_calls, kb) != NULL); } /* v68 KP + Rang */
            CHK(f, blur_on_n == 0 && blur_samp_n == 0); /* v73: keine Unschaerfe mehr (Abdunkeln im Film) */
            pad_ly = 32767; for (k = 0; k < 10; k++) ((Fn)(mem + RVA_DEMO_UPDATE))((long long)demo_scene, 0, 0, 0);
            CHK(f, st_init == 1 && st_upd == 10 && mv_y == y0);                    /* gehalten: nicht erneut, steht */
            CHK(f, blur_on_n == 0 && blur_off_n == 0);
            /* v75: Punkt 1 "Online Profil" (IsOpenMemory) sichtbar, Texte */
            CHK(f, *(int *)(st_cb + 0x24) == 1 && !strcmp(msg_txt("advStartMenu_014"), "Online Profil") &&
                   !strcmp(msg_txt("advStartMenu_008"), "Bearbeite deine Ninja-Info-Karte."));
            g_st_mem_patched = 1;
            pad_btn = 0; pad_ly = 0; *(int *)(st_cb + 0x18) = 5; /* v75: 5 = Erhoehen (ohne Funktion) */
            ((Fn)(mem + RVA_DEMO_UPDATE))((long long)demo_scene, 0, 0, 0);
            CHK(f, st_fin == 1 && st_del == 1 && g_st.obj == NULL && g_st.sel == 5 && !g_tf.pending);
            CHK(f, g_msg_scope == 0 && nh_msg_by_key(NULL, "eventcheck_000", NULL, NULL) == NULL);
            CHK(f, blur_off_n == 0 && strstr(xh_calls, ";Out;") && xh_rel == 0); /* v73 */
            printf("  Startmenue: auf/zu %d/%d, Updates %d, Kopfzeile %s\n", st_init, st_del, st_upd, xh_calls);
        }
        {   /* v46: leichter Stick = gehen, R2 = sprinten (Duell-Rennen), Chakra */
            float y0 = mv_y, x0 = mv_x;
            pad_ly = 16000;                                                         /* ~0,49: gehen */
            for (i = 0; i < 30; i++) ((Fn)(mem + RVA_DEMO_UPDATE))((long long)demo_scene, 0, 0, 0);
            printf("  gehen 30 Bilder: %.1f cm (soll %.1f), Animation %s\n", mv_y - y0, 30 * FL_WALK, anim_last);
            CHK(f, !strcmp(anim_last, "1nrtnhwlk0_m") && fabsf(mv_y - y0 - 30 * FL_WALK) < 1.0f && fabsf(mv_x - x0) < 0.5f);
            CHK(f, g_fl.chakra == 1.0f);
            y0 = mv_y; pad_ly = 16000; pad_rt = 255;                                /* R2 + leichter Stick: Sprint geht vor */
            for (i = 0; i < 30; i++) ((Fn)(mem + RVA_DEMO_UPDATE))((long long)demo_scene, 0, 0, 0);
            printf("  sprinten 30 Bilder: %.1f cm (soll %.1f), Animation %s, Chakra %.4f\n", mv_y - y0, 30 * fl_sprint_speed(), anim_last, g_fl.chakra);
            CHK(f, !strcmp(anim_last, "1nrtnhspr0") && fabsf(mv_y - y0 - 30 * fl_sprint_speed()) < 1.0f && g_fl.chakra < 1.0f);
            CHK(f, aura_new_n == 1 && aura_pos_n == 29 && aura_del_n == 0 && g_aura.made); /* v82: Aura einmal, folgt der Figur */
            CHK(f, fl_sprint_speed() >= 1.3f * 1.3f * FL_RUN - 0.01f && fl_sprint_speed() >= 30.0f); /* v48: +30 % */
            CHK(f, fabsf(fl_sprint_speed() - 1.3f * fl_motion()->duel) < 0.01f);
            g_fl.chakra = 0.0f; g_fl.ck_lock = 1;                                   /* leer: normales Rennen trotz R2 */
            pad_ly = 32767; ((Fn)(mem + RVA_DEMO_UPDATE))((long long)demo_scene, 0, 0, 0);
            CHK(f, !strcmp(anim_last, "1nrtnhrun0") && g_fl.ck_lock);
            CHK(f, aura_del_n == 1 && !g_aura.made); /* v82: Sprint vorbei -> Aura weg */
            g_fl.chakra = 1.0f; g_fl.ck_lock = 0; pad_rt = 0; pad_ly = 0;
            ((Fn)(mem + RVA_DEMO_UPDATE))((long long)demo_scene, 0, 0, 0);
            CHK(f, !strcmp(anim_last, "1nrtnut0"));
            g_fl.x = 0; g_fl.y = 1000; g_fl.z = 0; g_fl.vz = 0; g_fl.yaw = 90; g_fl.cam_yaw = 90; /* zurueck zum Start */
        }
        /* v46: Lauftempo +30 % -> gleiche Strecke wie bisher (400 Bilder bei Faktor 1.08), damit die Wand-Pruefung bleibt */
        const int nf = (int)(400 * 1.08f / FL_RUN_GAIN + 0.5f);
        pad_ly = 32767;                                                             /* Stick nach vorn */
        for (i = 0; i < nf; i++) ((Fn)(mem + RVA_DEMO_UPDATE))((long long)demo_scene, 0, 0, 0);
        float g = 0; int hg = col_ground(mv_x, mv_y, mv_z + COL_STEP_UP, &g);
        printf("  Kamera nach 400: Auge (%.1f, %.1f, %.1f) Ziel (%.1f, %.1f, %.1f) Abstand %.1f\n", cam_v[0], cam_v[1], cam_v[2], cam_v[3], cam_v[4], cam_v[5], g_fl.cam_cur);
        printf("  nach %d Bildern vorwaerts: (%.1f, %.1f, %.1f), Boden %.1f, Blick %.1f, Animation %s\n", nf, mv_x, mv_y, mv_z, g, dir_rz, anim_last);
        CHK(f, !strcmp(anim_last, "1nrtnhrun0") && fabsf(mv_y - (1000 + nf * FL_RUN)) < 1 && fabsf(mv_x) < 0.5f && hg && fabsf(g - mv_z) < 0.01f && mv_z < -150);
        CHK(f, strstr(mm_calls, "RequestClose;RequestOpen;") && !g_mm.closed);   /* v46: Minimap nach dem Menue wieder auf */
        CHK(f, (dir_rz == -999.0f || fabsf(dir_rz - 90) < 0.01f) && fabsf(cam_v[3] - mv_x) < 0.01f && fabsf(cam_v[4] - mv_y) < 0.01f && fabsf(cam_v[4] - cam_v[1] - FL_CAM_DIST) < 0.5f);
        {   /* v82: Kamera neigen - Abstand bleibt, Hoehe folgt dem Winkel, Grenzen */
            float d0 = sqrtf(FL_CAM_DIST * FL_CAM_DIST + (FL_CAM_H - FL_CAM_TH) * (FL_CAM_H - FL_CAM_TH));
            CHK(f, fabsf(cam_v[2] - cam_v[5] - (FL_CAM_H - FL_CAM_TH)) < 0.5f); /* Neigung 0 = wie bisher */
            g_fl.cam_pitch = FL_CAM_PITCH_MAX; fl_camera();
            float e = atan2f(FL_CAM_H - FL_CAM_TH, FL_CAM_DIST) + FL_CAM_PITCH_MAX * FL_PI / 180.0f;
            float hz = cam_v[2] - cam_v[5], hy = cam_v[4] - cam_v[1];
            printf("  v82 Kamera steil: Hoehe %.1f, waagerecht %.1f (Winkel %.1f)\n", hz, hy, atan2f(hz, hy) * 180.0f / FL_PI);
            CHK(f, fabsf(hz - sinf(e) * d0 * g_fl.cam_cur / FL_CAM_DIST) < 1.0f && fabsf(hy - cosf(e) * d0 * g_fl.cam_cur / FL_CAM_DIST) < 1.0f);
            g_fl.cam_pitch = FL_CAM_PITCH_MIN; fl_camera();
            CHK(f, cam_v[2] < cam_v[5] + 0.01f && cam_v[2] > cam_v[5] - 60.0f); /* fast waagerecht, knapp unter dem Ziel */
            g_fl.cam_pitch = 0; fl_camera();
        }
        pad_ly = 0; pad_lx = -32767;                                                /* nach links: gegen Westwand */
        for (i = 0; i < 300; i++) ((Fn)(mem + RVA_DEMO_UPDATE))((long long)demo_scene, 0, 0, 0);
        printf("  nach links gegen die Wand: x %.1f, Blick %.1f, Animation %s, Kamera-Abstand %.0f\n", mv_x, dir_rz, anim_last, g_fl.cam_cur);
        CHK(f, mv_x < -700 && mv_x > -1100 && fabsf(fabsf(dir_rz) - 180) < 0.01f && !strcmp(anim_last, "1nrtnut0") && fabsf(mv_y - (1000 + nf * FL_RUN)) < 60); /* steht an der Wand (Stand-Animation) */
        pad_lx = 0;
        ((Fn)(mem + RVA_DEMO_UPDATE))((long long)demo_scene, 0, 0, 0);
        CHK(f, !strcmp(anim_last, "1nrtnut0"));
        {   /* v45: laufende Bewohner */
            int frames = g_wk.frames, k, ground = 0, ptok = 0, walls = 0, segs = 0;
            printf("  Laeufer: %d, Bilder %d, Ort-Aufrufe %d, Dreh-Aufrufe %d, bewegt %d, zu schnell %d, Blick falsch %d, fremde Namen %d\n",
                   NH_WALK_N, frames, wk_pos_n, wk_rot_n, wk_moved, wk_fast, wk_badyaw, wk_badname);
            /* v82: nur Laeufer in der Naehe bekommen Ort-Aufrufe; weit weg geloescht, nah wieder angelegt */
            int vis = 0, near_ok = 1;
            for (k = 0; k < NH_WALK_N; k++) {
                float dx = g_wk.w[k].x - g_fl.x, dy = g_wk.w[k].y - g_fl.y, d = sqrtf(dx * dx + dy * dy);
                if (g_wk.w[k].gone != wk_gone_t[k]) near_ok = 0;
                if (g_wk.w[k].gone) { if (d < WK_NEAR) near_ok = 0; } else { vis++; if (d > WK_FAR) near_ok = 0; }
            }
            printf("  v82 Laeufer: %d sichtbar, %d geloescht, %d neu angelegt, Ort bei geloeschten %d\n", vis, wk_del_n, wk_new_n, wk_posgone);
            CHK(f, NH_WALK_N == 30 && frames > 700 && wk_pos_n > 0 && wk_pos_n < frames * NH_WALK_N && wk_badname == 0);
            CHK(f, wk_posgone == 0 && wk_newbad == 0 && near_ok && wk_del_n >= 1 && vis >= 1 && g_wk.hidden == NH_WALK_N - vis);
            CHK(f, wk_fast == 0 && wk_badyaw == 0 && wk_moved > wk_pos_n * 8 / 10 && wk_rot_n >= vis);
            for (k = 0; k < NH_WALK_N; k++) { /* Hoehe = Storm-4-Boden unter dem Laeufer */
                float g2 = 0;
                if (g_wk.w[k].gone) { ground++; continue; } /* v82: weit weg - keine Hoehe noetig */
                if (col_ground(wk_p[k][0], wk_p[k][1], wk_p[k][2] + 1.0f, &g2) && fabsf(g2 - wk_p[k][2]) < 0.01f) ground++;
            }
            for (k = 0; k < NH_WALK_PTS; k++) { /* Wegpunkte (Netz) liegen auf dem Kollisionsboden */
                float g2 = 0;
                if (col_ground(nh_walk_pt[k][0], nh_walk_pt[k][1], nh_walk_pt[k][2] + 100.0f, &g2) && fabsf(g2 - nh_walk_pt[k][2]) < 60.0f) ptok++;
            }
            for (k = 0; k < NH_WALK_N; k++) { /* Wege ohne Wanddurchgang (Kniehoehe ueber Netzboden) */
                const NhWalkDef *d = &nh_walk_def[k];
                for (int j = 0; j + 1 < d->n; j++) {
                    const float *a = nh_walk_pt[d->first + j], *b = nh_walk_pt[d->first + j + 1];
                    float nx, ny;
                    segs++;
                    walls += col_wall(a[0], a[1], a[2] + COL_PROBE_LO, b[0], b[1], &nx, &ny) != 0;
                }
            }
            printf("  Laeufer am Boden %d/%d, Wegpunkte auf Kollisionsboden %d/%d, Abschnitte mit Wand %d/%d\n",
                   ground, NH_WALK_N, ptok, NH_WALK_PTS, walls, segs);
            printf("  Laeufer 0 (%s, %.1f cm/Bild): (%.0f, %.0f, %.0f) Blick %.0f\n", nh_walk_def[0].name, nh_walk_def[0].speed,
                   wk_p[0][0], wk_p[0][1], wk_p[0][2], wk_r[0]);
            CHK(f, ground == NH_WALK_N && ptok * 100 >= NH_WALK_PTS * 95);
        }
        CHK(f, bgm_play_n == 1 && bgm_stop_n == 1); /* v48: nicht erneut gestartet */
        {   /* v82: Dreieck = Siegerpose (stehend), Dreieck nochmal = Ende; Select fuehrt nicht mehr hinaus */
            int pi = pose_find("1nrt");
            CHK(f, pi >= 0 && nh_win[pi].w1 > 0);
            int bs0 = bgm_stop_n, bp0 = bgm_play_n;
            pad_btn = 0x8000; ((Fn)(mem + RVA_DEMO_UPDATE))((long long)demo_scene, 0, 0, 0);
            CHK(f, g_pose.st == 1 && !strcmp(anim_last, "1nrtwin10"));
            /* v83: Track 03 (Cue 220) + Schild "Suche Gegner" */
            CHK(f, bgm_cue == NH_BGM_SUCHE && bgm_play_n == bp0 + 1 && bgm_stop_n == bs0 + 1 && g_sp.want && se_cancel_n == 0);
            CHK(f, g_pglow.made == 1); /* v85: Leuchten wie die Herausforderer */
            ((Fn)(mem + RVA_DEMO_UPDATE))((long long)demo_scene, 0, 0, 0); /* gehalten: kein Neustart */
            CHK(f, g_sp.ui != NULL); /* Schild im naechsten Bild angelegt */
            CHK(f, g_pose.st == 1 && !strcmp(anim_last, "1nrtwin10"));
            g_pose.t0 -= (int64_t)(10.0 * fl_qpf()); pad_btn = 0;
            ((Fn)(mem + RVA_DEMO_UPDATE))((long long)demo_scene, 0, 0, 0);
            CHK(f, g_pose.st == 2 && !strcmp(anim_last, "1nrtwin11"));
            pad_btn = 0x8000; ((Fn)(mem + RVA_DEMO_UPDATE))((long long)demo_scene, 0, 0, 0); pad_btn = 0;
            CHK(f, g_pose.st == 0 && !strcmp(anim_last, "1nrtnut0"));
            CHK(f, bgm_cue == NH_BGM_CUE && bgm_play_n == bp0 + 2 && !g_sp.want && se_cancel_n == 1); /* v83: Hub-Musik, Ton */
            CHK(f, g_pglow.made == 0);
            {   /* v83: Schild blendet weich aus (Deckkraft sinkt ueber SP_OUT) */
                g_sp.alpha = 1.0f; g_sp.t = fl_qpc() - (int64_t)(0.1 * fl_qpf());
                ((Fn)(mem + RVA_DEMO_UPDATE))((long long)demo_scene, 0, 0, 0);
                printf("  v83 Schild nach 0.1 s aus: Deckkraft %.2f\n", g_sp.alpha);
                CHK(f, g_sp.alpha > 0.7f && g_sp.alpha < 0.85f);
                g_sp.alpha = 0.0f;
                /* v84: waehrend der Suche pulsiert das Schild SP_LOW..1 */
                g_sp.want = 1; g_sp.alpha = 1.0f; g_sp.pulse = 0.001f;
                float mn = 2, mx = -1;
                for (int q = 0; q < 20; q++) {
                    g_sp.t = fl_qpc() - (int64_t)(0.1 * fl_qpf());
                    ((Fn)(mem + RVA_DEMO_UPDATE))((long long)demo_scene, 0, 0, 0);
                    if (g_sp.alpha < mn) mn = g_sp.alpha; if (g_sp.alpha > mx) mx = g_sp.alpha;
                }
                printf("  v84 Schild pulsiert: Deckkraft %.2f..%.2f\n", mn, mx);
                CHK(f, mn < SP_LOW + 0.05f && mx > 0.95f);
                g_sp.want = 0; g_sp.alpha = 0.0f; g_sp.pulse = 0;
            }
            ((Fn)(mem + RVA_DEMO_UPDATE))((long long)demo_scene, 0, 0, 0); /* losgelassen */
            pad_btn = 0x8000; ((Fn)(mem + RVA_DEMO_UPDATE))((long long)demo_scene, 0, 0, 0); pad_btn = 0;
            int v2 = nh_win[pi].w2 > 0;
            CHK(f, g_pose.st == 1 && !strcmp(anim_last, v2 ? "1nrtwin20" : "1nrtwin10")); /* abwechselnd */
            pad_lx = 32767; ((Fn)(mem + RVA_DEMO_UPDATE))((long long)demo_scene, 0, 0, 0); pad_lx = 0;
            CHK(f, g_pose.st == 0 && strcmp(anim_last, "1nrtwin20") && strcmp(anim_last, "1nrtwin10")); /* Laufen beendet */
            CHK(f, se_cancel_n == 2 && bgm_cue == NH_BGM_CUE && *(int32_t *)(fake_bgm + 0x84) == NH_BGM_CUE && !g_sp.want);
            CHK(f, g_pglow.made == 0);
            ((Fn)(mem + RVA_DEMO_UPDATE))((long long)demo_scene, 0, 0, 0);
            pad_btn = 0x20; ((Fn)(mem + RVA_DEMO_UPDATE))((long long)demo_scene, 0, 0, 0); pad_btn = 0;
            CHK(f, fade_n == 0 && !g_fl.leaving); /* Select: bleibt im Hub */
            printf("  v82 Siegerpose + Select: %d\n", f);
        }
        /* Verlassen jetzt ueber das Startmenue (Select dort -> Ja/Nein -> Ergebnis 0) */
        pad_btn = 0x10; ((Fn)(mem + RVA_DEMO_UPDATE))((long long)demo_scene, 0, 0, 0); pad_btn = 0;
        *(int *)(st_cb + 0x38) = 0; ((Fn)(mem + RVA_DEMO_UPDATE))((long long)demo_scene, 0, 0, 0);
        CHK(f, fade_n == 1 && fade_frames == 30);
        CHK(f, bgm_stop_n == 2 + 4 && *(int32_t *)(fake_bgm + 0x84) == -1); /* v48: Musik beim Verlassen aus (v83: +4 Pose) */
        for (i = 0; i < 31; i++) ((Fn)(mem + RVA_DEMO_UPDATE))((long long)demo_scene, 0, 0, 0);
        CHK(f, *(int *)(demo_scene + 0x128 + 0x54) == 0);
        ((Fn)(mem + RVA_DEMO_UPDATE))((long long)demo_scene, 0, 0, 0);
        CHK(f, *(int *)(demo_scene + 0x128 + 0x54) == 2 && *(int *)(demo_scene + 0x128 + 0x64) == 1);
        CHK(f, fabsf(mm_y - mv_y) < 0.01f && fabsf(mm_x - mv_x) < 0.01f && mm_unload == 0);
        printf("  Freilauf: %d\n", f); t &= f;
    }
    removed_count = 0;
    *(int *)(demo_scene + 0x128 + 0x50) = 2; ((Fn)(mem + RVA_DEMO_UPDATE))((long long)demo_scene, 0, 0, 0);
    ((Fn)(mem + RVA_DEMO_UPDATE))((long long)demo_scene, 0, 0, 0);                 /* nur einmal */
    t &= back_id == 7 && removed_count == 1 && clear_n == 1;
    t &= mm_unload == 1 && mm_dtor - np_made == 1 && !g_mm.ui && g_mm.state == 0 && !g_nbs[0].np_ui; /* v58: Namensschild mit frei */
    t &= xh_rel == 1 && xh_dtor == 1 && !g_fx.hdr && blur_off_n == 0; /* v73 */              /* v44: Kopfzeile frei */
    t &= bgm_stop_n == 2 + 4 && bgm_play_n == 1 + 4 && !g_bgm.on;                  /* v48: kein zweiter Stopp (v83: +4 Pose) */
    t &= !g_sp.ui && !g_sp.want;                                                    /* v83: Schild frei */
    t &= *(uint64_t *)(mem + 0x17b4020) == (uint64_t)(mem + 0x17b4070) && *(uint64_t *)(mem + 0x17b4028) == (uint64_t)(mem + 0x17b4088);                                         /* End -> Pop bis 0x7, advDemoId weg */
    t &= !g_roster_swapped && !g_nh_param[0] && !g_nh_param[1];
    t &= g_nh_stage == NH_OFF && !g_nh_keep_bg && count_lines("gewaehlt=46") == 1 && count_lines("level.1nrt=1") == 1;
    t &= vec == *(uint8_t ***)(mgr + 0x30);
    printf("  Ablauf bestaetigt: %d\n", t); ok &= t;

    printf("--- 3. Hauptmenue wieder aufbauen: GetSelectMode 5 -> 20, andere Werte unveraendert\n");
    *(int *)(cb + 0x10) = 5; flash(0, 0); t = *(int *)(cb + 0x10) == 20;
    *(int *)(cb + 0x10) = 2; flash(0, 0); t &= *(int *)(cb + 0x10) == 2;
    t &= bgsite(0, 0, 0, 0) == (long long)bg;
    printf("  Cursor/Hintergrund: %d\n", t); ok &= t;

    printf("--- 4. Ninja Heroes, abgebrochen (nichts speichern)\n");
    back_id = -1; flash(1, 20);
    ((Fn)(mem + RVA_SCENE_CHANGE))(0, 0x163, 0, 0); onenter(1, 7, 0);
    memset(sm, 0, sizeof sm); ((Fn)(mem + RVA_BMS_LOAD_CTRL))((long long)sm, 0, 0, 0);
    t = ((Fn)(mem + RVA_SCENE_CHANGE))(0, 0x175, 0, 0) == 0x149;
    onenter(2, 0x149, 0);
    t &= onenter_ran == 0 && back_id == 7 && count_lines("gewaehlt=") == 1 && !g_roster_swapped && g_nh_stage == NH_OFF;
    printf("  Abbruch: %d\n", t); ok &= t;

    printf("--- 5. Rueckfall: Hauptmenue nicht im Stapel -> Freier-Kampf-Menue\n");
    back_id = -1; in_stack_ret = 0; flash(1, 20);
    ((Fn)(mem + RVA_SCENE_CHANGE))(0, 0x163, 0, 0); onenter(1, 7, 0);
    memset(sm, 0, sizeof sm); ((Fn)(mem + RVA_BMS_LOAD_CTRL))((long long)sm, 0, 0, 0);
    ((Fn)(mem + RVA_SCENE_CHANGE))(0, 0x175, 0, 0);
    onenter(2, 0x149, 0);
    t = onenter_ran == 1 && back_id == -1 && g_nh_stage == NH_OFF && !g_roster_swapped && count_lines("gewaehlt=") == 1;
    printf("  Rueckfall: %d\n", t); ok &= t;

    printf("--- 6. Bestaetigt, dann anderer Modus: Zustand wird zurueckgesetzt\n");
    flash(1, 20); flash(1, 4); t = g_nh_stage == NH_OFF; ok &= t; printf("  Ruecksetzen: %d\n", t);

    printf("--- 7. Abfrage Fortfahren/Neu anfangen (Speicherstand vorhanden: Figur 46)\n");
    in_stack_ret = 3; back_id = -1; flash(1, 20);
    ui_closed = 0; decide(); t = *(int *)(menu + 0x54) == 0x1c && dlg_ctor == 0;       /* wartet nativ (Animation laeuft) */
    ui_closed = 1; decide(); t &= *(int *)(menu + 0x54) == 0 && dlg_ctor == 1 && dlg_open == 1 && !strcmp(dlg_msg, "advMainMenu_007");
    decide(); t &= *(int *)(menu + 0x54) == 0 && dlg_ctor == 1;                         /* Fenster offen: Decide haelt */
    *(int *)(g_nh_dlg + 0x1d0) = 1; *(int *)(g_nh_dlg + 0x1d4) = 3;                    /* Nein */
    decide(); t &= *(int *)(menu + 0x54) == 0x1c && dlg_close == 1 && dlg_free == 1 && !g_nh_dlg && g_nh_continue;
    decide(); t &= dlg_ctor == 1;                                                       /* nur einmal */
    t &= ((Fn)(mem + RVA_SCENE_CHANGE))(0, 0x163, 0, 0) == 3 && g_nh_stage == NH_BMS;
    load_type = -1; onenter(1, 7, 0); t &= onenter_ran == 1 && load_type == -1;           /* kein Lade-Symbol */
    ready_val = 0; loads = 0;
    memset(sm, 0, sizeof sm); t &= ((Fn)(mem + RVA_BMS_LOAD_CTRL))((long long)sm, 0, 0, 0) == 1;
    t &= g_nh_stage == NH_DEMO_LOAD && g_nh_cont_hub && load_type == 1 && loads == 3 && !g_roster_swapped && !strcmp(g_hub_code, "1nrt");
    t &= ((Fn)(mem + RVA_BMS_LOAD_CTRL))((long long)sm, 0, 0, 0) == 1;                 /* 0x3 bleibt in Load */
    ready_val = 1; ((Fn)(mem + RVA_BMS_UPDATE))((long long)scene, 0, 0, 0);
    t &= g_nh_stage == NH_DEMO && str_inserted == 2;
    onenter(2, SCENE_DEMO, 0); t &= back_id == 7 && g_nh_stage == NH_OFF && count_lines("gewaehlt=") == 1;
    printf("  Nein -> Hub mit gespeicherter Figur: %d\n", t); ok &= t;
    back_id = -1; flash(1, 20); decide();
    t = g_nh_dlg_step == 1 && g_msg_scope == NH_MSG_ASK && !strcmp(msg_txt("MSG_Yes"), "Neues Spiel");
    *(int *)(g_nh_dlg + 0x1d0) = 0; *(int *)(g_nh_dlg + 0x1d4) = 3;                    /* Neues Spiel */
    decide(); t &= *(int *)(menu + 0x54) == 0 && dlg_ctor == 3 && dlg_free == 2 && g_nh_dlg && g_nh_dlg_step == 2;
    t &= g_msg_scope == NH_MSG_ASK2 && strstr(msg_txt("advMainMenu_007"), "Fortschritt") && !nh_msg_by_key(NULL, "MSG_Yes", NULL, NULL);
    *(int *)(g_nh_dlg + 0x1d0) = 1; *(int *)(g_nh_dlg + 0x1d4) = 3;                    /* Rueckfrage: Nein */
    decide(); t &= *(int *)(menu + 0x54) == 0 && dlg_ctor == 4 && g_nh_dlg_step == 1 && g_msg_scope == NH_MSG_ASK;
    *(int *)(g_nh_dlg + 0x1d0) = 0; *(int *)(g_nh_dlg + 0x1d4) = 3; decide();          /* Neues Spiel */
    *(int *)(g_nh_dlg + 0x1d0) = 0; *(int *)(g_nh_dlg + 0x1d4) = 3;                    /* Rueckfrage: Ja */
    decide(); t &= *(int *)(menu + 0x54) == 0x1c && !g_nh_continue && g_nh_reset_pending && !g_nh_dlg && dlg_free == 5;
    t &= g_msg_scope == 0;
    ((Fn)(mem + RVA_SCENE_CHANGE))(0, 0x163, 0, 0);
    load_type = -1; onenter(1, 7, 0); t &= load_type == 4 && !g_nh_cont_hub;
    memset(sm, 0, sizeof sm); t &= ((Fn)(mem + RVA_BMS_LOAD_CTRL))((long long)sm, 0, 0, 0) == 1 && *(int *)(sm + 0x80) == 1;
    t &= ((Fn)(mem + RVA_SCENE_CHANGE))(0, 0x175, 0, 0) == 0x149 && g_nh_stage == NH_CHARSEL;
    onenter(2, 0x149, 0); t &= back_id == 7 && g_nh_stage == NH_OFF;
    t &= !g_nh_reset_pending && count_lines("gewaehlt=46") == 1;                     /* Abbruch: Fortschritt bleibt */
    printf("  Neues Spiel -> Rueckfrage -> Figurenauswahl: %d\n", t); ok &= t;
    flash(1, 20); decide(); *(int *)(g_nh_dlg + 0x1d0) = -1; *(int *)(g_nh_dlg + 0x1d4) = 3; decide();
    t = g_nh_continue == 1; flash(1, 4); t &= g_nh_stage == NH_OFF;
    printf("  Zurueck = Fortfahren: %d\n", t); ok &= t;

    printf("--- 8. Neues Spiel bestaetigt + Figur gewaehlt -> Fortschritt zurueckgesetzt (Sicherung _alt)\n");
    remove("ninjaheroes_save_alt.txt");
    { FILE *sf = fopen("ninjaheroes_save.txt", "a"); fprintf(sf, "item.BATTLE_ITEM76=9\nryo=4321\n"); fclose(sf); }
    back_id = -1; flash(1, 20); decide();
    *(int *)(g_nh_dlg + 0x1d0) = 0; *(int *)(g_nh_dlg + 0x1d4) = 3; decide();          /* Neues Spiel */
    *(int *)(g_nh_dlg + 0x1d0) = 0; *(int *)(g_nh_dlg + 0x1d4) = 3; decide();          /* Ja */
    t = g_nh_reset_pending && !g_nh_continue;
    ((Fn)(mem + RVA_SCENE_CHANGE))(0, 0x163, 0, 0); onenter(1, 7, 0);
    memset(sm, 0, sizeof sm); ((Fn)(mem + RVA_BMS_LOAD_CTRL))((long long)sm, 0, 0, 0);
    t &= ((Fn)(mem + RVA_SCENE_CHANGE))(0, 0x175, 0, 0) == 0x149 && g_nh_stage == NH_CHARSEL;
    *(int *)(g_nh_param[0] + 0xf0) = 46; *(int *)(g_nh_param[1] + 0xf0) = 46;
    onenter(2, 0x149, 1);
    t &= !g_nh_reset_pending && count_lines_in("ninjaheroes_save_alt.txt", "ryo=4321") == 1;
    t &= count_lines("ryo=4321") == 0 && count_lines("item.") == 0 && count_lines("gewaehlt=46") == 1 && count_lines("level.1nrt=1") == 1;
    t &= !g_inv_loaded && g_ryo == 0;
    printf("  Fortschritt zurueckgesetzt: %d\n", t); ok &= t;

    printf("--- 9. v49 Bandai-Warenhaus: Konoha-Tuer -> Laden -> Ausgang -> Konoha-Tuer, Musik laeuft durch\n");
#define DEMO_UPD() ((Fn)(mem + RVA_DEMO_UPDATE))((long long)demo_scene, 0, 0, 0)
    {
        int f = 1, i, ins0, play0, stop0, rem0, wk0, mv0, cam0;
        put_jmp(mem + RVA_CAST_FIND, (void *)f_castfind);
        back_id = -1; load_type = -1; ready_val = 1;
        ((Fn)(mem + RVA_BMS_UPDATE))((long long)scene, 0, 0, 0);
        CHK(f, g_nh_stage == NH_DEMO && !strcmp(str_val, "nh_hub_1nrt") && g_area == AREA_KONOHA && !g_area_door);
        *(int *)(demo_scene + 0x128 + 0x50) = 0; DEMO_UPD();
        *(int *)(demo_scene + 0x128 + 0x50) = 1;
        for (i = 0; i < 80; i++) DEMO_UPD();
        CHK(f, g_fl.active && g_bgm.on && *(int32_t *)(fake_bgm + 0x84) == NH_BGM_CUE);
        play0 = bgm_play_n; stop0 = bgm_stop_n;
        g_fl.x = NH_DOOR_KONOHA_FROM_X; g_fl.y = NH_DOOR_KONOHA_FROM_Y; g_fl.z = NH_DOOR_KONOHA_FROM_Z; g_fl.vz = 0;
        { float g; if (col_ground(g_fl.x, g_fl.y, g_fl.z + COL_STEP_UP, &g)) g_fl.z = g; }
        g_fl.yaw = 0; g_fl.cam_yaw = 0; fade_n = 0;
        pad_ly = 32767;                                                             /* auf die Ladentuer zu (+x) */
        for (i = 0; i < 60 && !g_fl.leaving; i++) DEMO_UPD();
        pad_ly = 0;
        printf("  Konoha-Tuer nach %d Bildern bei (%.0f, %.0f, %.0f)\n", i, g_fl.x, g_fl.y, g_fl.z);
        CHK(f, g_fl.leaving && g_area_next == AREA_SHOP && fade_n == 1 && fade_frames == 30 && bgm_stop_n == stop0);
        for (i = 0; i < 32; i++) DEMO_UPD();
        CHK(f, *(int *)(demo_scene + 0x128 + 0x54) == 2 && *(int *)(demo_scene + 0x128 + 0x64) == 1);
        rem0 = removed_count; ins0 = str_inserted;
        onenter(2, SCENE_DEMO, 0);                                                  /* 0x14a schliesst sich selbst */
        CHK(f, onenter_ran == 0 && g_area == AREA_SHOP && g_area_push && g_area_door && back_id == -1);
        CHK(f, g_nh_stage == NH_DEMO && load_type == 4 && removed_count == rem0 + 1 && !g_mm.ui && g_bgm.on);
        CHK(f, *(uint64_t *)(mem + 0x17b4028) != (uint64_t)(mem + 0x17b4088));    /* Haus-Bibliothek bleibt sa70z */
        ((Fn)(mem + RVA_BMS_UPDATE))((long long)scene, 0, 0, 0);
        CHK(f, !g_area_push && !strcmp(str_val, "nh_shop_1nrt") && str_inserted == ins0 + 1 && g_nh_stage == NH_DEMO);
        castfind_ok = 0; mv0 = mv_n; wk0 = wk_pos_n; cam0 = cam_n;
        *(int *)(demo_scene + 0x128 + 0x50) = 0; DEMO_UPD();
        CHK(f, g_fl.x == NH_DOOR_SHOP_FROM_X && g_fl.y == NH_DOOR_SHOP_FROM_Y && fabsf(g_fl.z - 2.0f) < 0.01f);
        CHK(f, g_fl.yaw == NH_DOOR_SHOP_YAW && col_cur == &col_sets[COL_SET_SHOP]);
        *(int *)(demo_scene + 0x128 + 0x50) = 1;
        for (i = 0; i < 3; i++) DEMO_UPD();
        CHK(f, mv_n == mv0 && cam_n == cam0);                                       /* Figur noch nicht angelegt */
        castfind_ok = 1; DEMO_UPD();
        printf("  Laden-Start: Figur (%.0f, %.0f, %.0f) Blick %.0f, Kamera (%.1f, %.1f, %.1f) -> (%.1f, %.1f, %.1f)\n",
               mv_x, mv_y, mv_z, dir_rz, cam_v[0], cam_v[1], cam_v[2], cam_v[3], cam_v[4], cam_v[5]);
        CHK(f, mv_n == mv0 + 1 && mv_x == 0.0f && mv_y == -600.0f && fabsf(dir_rz - 90.0f) < 0.01f);
        /* v50: Storm-4-Kamera (Nordost-Ecke, wie build_hub.shop_camera(0, -600, 2)) */
        CHK(f, fabsf(cam_v[0] - 490.0f) < 0.01f && fabsf(cam_v[1] - 14.0f) < 0.01f && fabsf(cam_v[2] - 187.0f) < 0.01f);
        CHK(f, fabsf(cam_v[3] + 61.50f) < 0.05f && fabsf(cam_v[4] + 545.42f) < 0.05f && fabsf(cam_v[5] - 149.24f) < 0.05f);
        CHK(f, cam_v[6] == 47.6f);
        for (i = 0; i < 75; i++) DEMO_UPD();
        CHK(f, g_fl.active && wk_pos_n == wk0 && bgm_play_n == play0 && bgm_stop_n == stop0); /* keine Laeufer, Musik weiter */
        CHK(f, fabsf(mm_x - NH_DOOR_KONOHA_TO_X) < 0.01f && fabsf(mm_y - NH_DOOR_KONOHA_TO_Y) < 0.01f || g_mm.state != 3);
        {
            float y0 = g_fl.cam_yaw, d0 = hypotf(g_fl.x - 490.0f, g_fl.y - 14.0f), ang;
            pad_ly = 32767;                                                         /* vorwaerts = vom Bild weg */
            for (i = 0; i < 6; i++) DEMO_UPD();
            pad_ly = 0;
            ang = atan2f(g_fl.y + 600.0f, g_fl.x) * 180.0f / FL_PI;
            printf("  Laden vorwaerts 6 Bilder: (%.0f, %.0f), Richtung %.1f, Kamera-Blick vorher %.1f / jetzt %.1f\n",
                   g_fl.x, g_fl.y, ang, y0, g_fl.cam_yaw);
            CHK(f, fabsf(y0 + 134.59f) < 0.05f && fabsf(fl_angdiff(ang, y0)) < 10.0f);
            CHK(f, hypotf(g_fl.x - 490.0f, g_fl.y - 14.0f) > d0 + 50.0f && !g_fl.leaving);
        }
        g_fl.x = 7.0f; g_fl.y = -485.0f; DEMO_UPD();                                /* Naruto-Ort im Storm-4-Bild 2 */
        printf("  Storm-4-Bildstelle (7, -485): Kamera (%.1f, %.1f, %.1f) -> (%.2f, %.2f, %.2f), Blick %.2f\n",
               cam_v[0], cam_v[1], cam_v[2], cam_v[3], cam_v[4], cam_v[5], g_fl.cam_yaw);
        CHK(f, fabsf(cam_v[0] - 490.0f) < 0.01f && fabsf(cam_v[1] - 14.0f) < 0.01f && fabsf(g_fl.cam_yaw + 140.07f) < 0.05f);
        CHK(f, fabsf(cam_v[3] + 42.51f) < 0.05f && fabsf(cam_v[4] + 431.78f) < 0.05f && fabsf(cam_v[5] - 133.36f) < 0.05f);
        g_fl.x = -100.0f; g_fl.y = -250.0f; DEMO_UPD();                             /* Nordhaelfte (frei): Auge rutscht nach Sueden */
        printf("  Laden Nord (-100, -250): Kamera (%.1f, %.1f, %.1f), Blick %.1f\n", cam_v[0], cam_v[1], cam_v[2], g_fl.cam_yaw);
        CHK(f, fabsf(cam_v[0] - 490.0f) < 0.01f && fabsf(cam_v[1] + 127.0f) < 0.01f && fabsf(cam_v[2] - 187.0f) < 0.01f);
        {   /* v51: Verkaeuferin mit A ansprechen - Figur steht (auch mit Stick), Sprechfenster, Ladenmenue mit
               Unschaerfe, Abschied, danach wieder frei */
            put_jmp(mem + RVA_CAP_FRAME, (void *)f_cap_frame); put_jmp(mem + RVA_CAP_SHOW, (void *)f_cap_show);
            put_jmp(mem + RVA_CAP_CLOSE, (void *)f_cap_close); put_jmp(mem + RVA_CAP_DELETE, (void *)f_cap_del);
            put_jmp(mem + RVA_WIN_CLOSED, (void *)f_win_closed);
            *(uint8_t **)(fake_sm + 0xb8) = fake_win;
            int b0 = blur_on_n, bo0 = blur_off_n, mv1;
            float x1;
            g_fl.x = -235.0f; g_fl.y = -428.0f; g_fl.yaw = 170.0f; DEMO_UPD();
            CHK(f, g_sh.state == SH_IDLE && cap_n == 0);
            pad_btn = 0x1000; pad_ly = 32767; DEMO_UPD();                           /* A + Stick im selben Bild */
            mv1 = mv_n; x1 = g_fl.x;
            for (i = 0; i < 25; i++) DEMO_UPD();
            printf("  Laden-Gespraech: Zustand %d, Sprechfenster %s, Figur (%.0f, %.0f) Blick %.0f\n", g_sh.state, cap_key,
                   g_fl.x, g_fl.y, dir_rz);
            CHK(f, g_sh.state == SH_HELLO && cap_n == 1 && !strcmp(cap_key, "town_shop_0002") && g_fl.x == -235.0f);
            CHK(f, g_fl.x == x1 && mv_n == mv1 && fabsf(dir_rz - 180.0f) < 0.01f && g_msg_scope == NH_MSG_SHOP);
            CHK(f, !strcmp(msg_txt("town_shop_0002"), "Willkommen!") && blur_on_n == b0);   /* Sprechfenster: keine Unschaerfe */
            pad_btn = 0; pad_ly = 0; DEMO_UPD(); pad_btn = 0x1000; DEMO_UPD(); pad_btn = 0;
            CHK(f, cap_close_n == 1 && cap_del_n == 0);
            win_closed = 1; DEMO_UPD();
            CHK(f, cap_del_n == 1 && g_sh.state == SH_CMN_LOAD && g_sh.cmn && blur_on_n == b0); /* v73: keine Unschaerfe */
            CHK(f, g_mm.state != 3 || g_mm.closed == 1);                            /* Minimap zu */
            g_sh.state = SH_CMN; g_sh.cmn_closed = 1; DEMO_UPD();                   /* Menue abgebrochen (Flash SetClosed) */
            CHK(f, g_sh.state == SH_BYE && !g_sh.cmn && cap_n == 2 && !strcmp(cap_key, "town_shop_0003"));
            CHK(f, blur_off_n == bo0 && g_fl.x == x1); /* v73 */
            for (i = 0; i < SH_CAP_MIN; i++) DEMO_UPD();
            pad_btn = 0x1000; DEMO_UPD(); pad_btn = 0; DEMO_UPD();
            CHK(f, g_sh.state == SH_IDLE && cap_del_n == 2 && g_msg_scope == 0 && !strcmp(msg_txt("town_shop_0002"), ""));
            CHK(f, g_mm.state != 3 || g_mm.closed == 0);                            /* Minimap wieder da */
            pad_ly = 32767; DEMO_UPD(); DEMO_UPD(); pad_ly = 0;
            printf("  nach dem Gespraech frei: Figur (%.0f, %.0f)\n", g_fl.x, g_fl.y);
            CHK(f, g_fl.x != x1 || g_fl.y != -428.0f);
            g_fl.x = -100.0f; g_fl.y = -250.0f; DEMO_UPD();                         /* zurueck in die Nordhaelfte */
        }
        for (i = 0; i < 120 && !g_fl.leaving; i++) {                               /* Stick jedes Bild zur Tuer lenken */
            float r = g_fl.cam_yaw * FL_PI / 180.0f, dx = NH_DOOR_SHOP_TO_X - g_fl.x, dy = NH_DOOR_SHOP_TO_Y - g_fl.y;
            float dl = sqrtf(dx * dx + dy * dy);
            dx /= dl; dy /= dl;
            pad_ly = (SHORT)(32000.0f * (dx * cosf(r) + dy * sinf(r)));
            pad_lx = (SHORT)(32000.0f * (dx * sinf(r) - dy * cosf(r)));
            DEMO_UPD();
        }
        pad_ly = pad_lx = 0;
        printf("  Laden-Ausgang nach %d Bildern bei (%.0f, %.0f, %.0f)\n", i, g_fl.x, g_fl.y, g_fl.z);
        CHK(f, g_fl.leaving && g_area_next == AREA_KONOHA && bgm_stop_n == stop0);
        for (i = 0; i < 32; i++) DEMO_UPD();
        onenter(2, SCENE_DEMO, 0);
        CHK(f, onenter_ran == 0 && g_area == AREA_KONOHA && g_area_push && g_area_door && back_id == -1);
        ((Fn)(mem + RVA_BMS_UPDATE))((long long)scene, 0, 0, 0);
        CHK(f, !strcmp(str_val, "nh_hub_1nrt"));
        *(int *)(demo_scene + 0x128 + 0x50) = 0; DEMO_UPD();
        CHK(f, g_fl.x == NH_DOOR_KONOHA_FROM_X && g_fl.y == NH_DOOR_KONOHA_FROM_Y && g_fl.yaw == NH_DOOR_KONOHA_YAW);
        CHK(f, col_cur == &col_sets[COL_SET_KONOHA]);
        *(int *)(demo_scene + 0x128 + 0x50) = 1;
        for (i = 0; i < 80; i++) DEMO_UPD();
        printf("  zurueck in Konoha: Figur (%.0f, %.0f, %.0f) Blick %.0f, Kamera-Abstand %.0f\n", mv_x, mv_y, mv_z, dir_rz, g_fl.cam_cur);
        CHK(f, g_fl.active && fabsf(mv_x - NH_DOOR_KONOHA_FROM_X) < 0.01f && fabsf(mv_y - NH_DOOR_KONOHA_FROM_Y) < 0.01f);
        CHK(f, fabsf(fabsf(dir_rz) - 180.0f) < 0.01f && wk_pos_n > wk0 && bgm_play_n == play0 && bgm_stop_n == stop0 && g_bgm.on);
        {   /* v54: Ninja Battle Schritt 1 - Kakashi ansprechen, Ja/Nein, Kampf anfordern, Rueckkehr an dieselbe Stelle */
            int g = 1, dc0, df0, fd0, cl0, rm0, ins1, cr0, rq0, sb0, pl0, sc0;
            float gz = 0.0f, d, nx1, ny1, want;
            static uint8_t bres[0x40];
            uint8_t *scm = *(uint8_t **)(mem + RVA_SCENE_MGR_PTR), *bp1;
#define NB_AT(px, py, pyaw) do { g_fl.x = (px); g_fl.y = (py); g_fl.yaw = (pyaw); g_fl.vz = 0; \
                                 if (col_ground(g_fl.x, g_fl.y, 300.0f, &gz)) g_fl.z = gz; } while (0)
            printf("--- 10. v54 Ninja Battle: Kakashi -> Ja/Nein -> Kampf 0x15c -> zurueck an dieselbe Stelle\n");
#define KB g_nbs[0]
            {   /* v64: Kakashi auf Platz 1 fest hinstellen (Ein-/Wegspringen: eigener Abschnitt) */
                res_ready = 1;
                CHK(g, KB.st == NBS_FREE && nbs_pick(0) && nbs_load(0) && nbs_loaded(0) && !strcmp(KB.code, "2kks"));
                KB.cx = -250.0f; KB.cy = 1700.0f; CHK(g, col_ground(KB.cx, KB.cy, 300.0f, &gz)); KB.cz = KB.z = gz;
                KB.cyaw = atan2f(1000.0f - 1700.0f, 0.0f + 250.0f) * 180.0f / FL_PI;
                KB.name = 3; KB.rank = 23; KB.kp = nb_kp_in_rank(23); KB.stay = -1000000;
                CHK(g, nbs_create(0, "nut0") && nb_created); KB.st = NBS_STAND;
                CHK(g, KB.kp >= NB_RANK_KP[22] && KB.kp < NB_RANK_KP[23] && nb_rank_of_kp(KB.kp) == 23);
            }
            CHK(g, KB.st == NBS_STAND && !g_nb.fought && g_nb.state == NB_IDLE && nb_created);
            CHK(g, !strcmp(nb_create_args, "2kks|data/spc/2kksbod1.xfbin|2kksbod1"));
            CHK(g, nb_mv[0] == -250.0f && nb_mv[1] == 1700.0f && col_ground(-250.0f, 1700.0f, 300.0f, &gz) && nb_mv[2] == gz);
            CHK(g, fabsf(nb_dir - atan2f(-700.0f, 250.0f) * 180.0f / FL_PI) < 0.01f && nb_foot_v == 0 && nb_reset_n >= 1);
            CHK(g, !strcmp(nb_motion_args, "data/rpg/2kksbod1r.xfbin|2kksnut0|0"));
            printf("  Kakashi bei (%.0f, %.0f, %.1f), Blick %.1f\n", nb_mv[0], nb_mv[1], nb_mv[2], nb_dir);
            {   /* neue Hub-Szene: wieder hinstellen erst mit Hub-Figur, nur in Konoha; misslingt es 3x: Platz frei */
                static NbSlot sv; memcpy(&sv, &KB, sizeof sv);
                cr0 = nb_create_n;
                nbs_scene_reset(); CHK(g, KB.st == NBS_BACK);
                castfind_ok = 0; nb_created = 0;
                nb_world_step(); CHK(g, nb_create_n == cr0 && KB.st == NBS_BACK);
                castfind_ok = 1; g_area = AREA_SHOP; nb_world_step(); CHK(g, nb_create_n == cr0); g_area = AREA_KONOHA;
                nb_create_fail = 1; res_unload_n = 0;
                for (i = 0; i < 5; i++) nb_world_step();
                CHK(g, nb_create_n == cr0 + 3 && KB.st == NBS_FREE && !KB.pick && res_unload_n == 2 && KB.t == NB_GAP_S * NB_FPS);
                nb_create_fail = 0;
                memcpy(&KB, &sv, sizeof sv); KB.st = NBS_BACK;
                nb_world_step(); CHK(g, nb_create_n == cr0 + 4 && KB.st == NBS_STAND && nb_created && nb_mv[0] == -250.0f);
                KB.fought = 1; nbs_scene_reset(); CHK(g, KB.st == NBS_GONE); /* bekaempft: weg */
                memcpy(&KB, &sv, sizeof sv); nb_world_step(); CHK(g, nb_create_n == cr0 + 4);
            }
            {   /* v56: Leuchten (4 x violett an Armen/Beinen) + !-Zeichen ueber dem Kopf, zur Kamera gedreht */
                KB.fx_made = 0; KB.fx_frames = 0; fx_create_n = 0; fx_pos_n = 0; fx_bad = 0; fx_bones_on = 0;
                memset(fx_icon_t, 0, sizeof fx_icon_t);
                *(uint8_t **)(fake_sm + 0x70) = NULL;                                  /* keine ccPlayer-Figur */
                g_fl.cam_yaw = 30.0f;
                nbs_fx_step(0);
                CHK(g, fx_create_n == 5 && fx_bad == 0 && KB.fx_made && KB.fx_bones == 0);
                CHK(g, !strcmp(fx_create_args[0], "nh_nb0_aura0|data/effect/3efadv.xfbin|3efadv_aura_v_eff00"));
                CHK(g, !strcmp(fx_create_args[3], "nh_nb0_aura3|data/effect/3efadv.xfbin|3efadv_aura_v_eff00"));
                CHK(g, !strcmp(fx_create_args[4], "nh_nb0_icon|data/ui/adv/adv_free_r00.xfbin|adv_adv_talkicon_buddy00"));
                CHK(g, fabsf(fx_p[4][0] - KB.cx) < 0.01f && fabsf(fx_p[4][2] - (KB.cz + 210.0f)) < 0.01f);
                for (i = 0; i < 4; i++) {
                    float dx = fx_p[i][0] - KB.cx, dy = fx_p[i][1] - KB.cy, dz = fx_p[i][2] - KB.cz;
                    CHK(g, dx * dx + dy * dy < 30.0f * 30.0f && dz > 60.0f && dz < 110.0f);
                }
                {   /* links (Blick cyaw, links = +90) */
                    float r = KB.cyaw * FL_PI / 180.0f;
                    CHK(g, (fx_p[0][0] - KB.cx) * -sinf(r) + (fx_p[0][1] - KB.cy) * cosf(r) > 20.0f);
                }
                /* v59: Blase zur Kamera - Normale (lokal Z) = (-cos k, -sin k, 0), lokal Y = oben, fuer alle Kamerawinkel */
                float *mt = (float *)(fx_icon_t + 0x4c);
                CHK(g, fx_rot_n > 0 && fx_rot[0] == -90.0f && fx_rot[2] == 0.0f);
                for (i = 0; i < 8; i++) {
                    float k = -170.0f + 45.0f * i, kr = k * FL_PI / 180.0f;
                    g_fl.cam_yaw = k; nb_fx_billboard(0);
                    CHK(g, fabsf(mt[8] + cosf(kr)) < 1e-4f && fabsf(mt[9] + sinf(kr)) < 1e-4f && fabsf(mt[10]) < 1e-4f);
                    CHK(g, fabsf(mt[4]) < 1e-4f && fabsf(mt[5]) < 1e-4f && fabsf(mt[6] - 1.0f) < 1e-4f);
                    CHK(g, fabsf(mt[0] * mt[5] * mt[10] + mt[1] * mt[6] * mt[8] + mt[2] * mt[4] * mt[9]
                                 - mt[2] * mt[5] * mt[8] - mt[1] * mt[4] * mt[10] - mt[0] * mt[6] * mt[9] - 1.0f) < 1e-3f); /* keine Spiegelung */
                }
                g_fl.cam_yaw = 30.0f; nb_fx_billboard(0);
                printf("  Leuchten ohne Knochen: Arm (%.0f %.0f %.0f), Zeichen %.0f cm hoch, Matrix geschrieben %d\n",
                       fx_p[0][0] - KB.cx, fx_p[0][1] - KB.cy, fx_p[0][2] - KB.cz, fx_p[4][2] - KB.cz, fx_rot_n);
                /* mit ccPlayer-Figur: Knochen; kein zweites Anlegen, nur Ort */
                *(uint8_t **)(fake_sm + 0x70) = fx_player; fx_bones_on = 1; KB.model_logged = 0;
                int p0 = fx_pos_n;
                nbs_fx_step(0);
                CHK(g, fx_create_n == 5 && fx_pos_n == p0 + 5 && KB.fx_bones == 5);
                CHK(g, fabsf(fx_p[0][1] - (KB.cy + 20.0f)) < 0.01f && fabsf(fx_p[0][2] - (KB.cz + 98.0f)) < 0.01f);
                CHK(g, fabsf(fx_p[4][2] - (KB.cz + 185.0f)) < 0.01f);
                /* Knochen noch nicht gestellt (Ursprung) -> feste Abstaende */
                fx_bones_on = 2; nbs_fx_step(0); CHK(g, KB.fx_bones == 0 && fabsf(fx_p[4][2] - (KB.cz + 210.0f)) < 0.01f); fx_bones_on = 1;
                /* Kamera dreht sich -> Blase folgt */
                g_fl.cam_yaw = 200.0f; nbs_fx_step(0);
                CHK(g, fabsf(mt[8] + cosf(200.0f * FL_PI / 180.0f)) < 1e-4f && fabsf(mt[9] + sinf(200.0f * FL_PI / 180.0f)) < 1e-4f && fabsf(mt[6] - 1.0f) < 1e-4f);
                /* nicht da: nichts */
                p0 = fx_pos_n; g_area = AREA_SHOP; nb_world_step(); CHK(g, fx_pos_n == p0); g_area = AREA_KONOHA;
                nb_world_step(); CHK(g, fx_pos_n == p0 + 5); /* stehend: jedes Bild */
                *(uint8_t **)(fake_sm + 0x70) = NULL; fx_bones_on = 0;
            }
            {   /* v58: Namensschild unter der Blase (Revolution-Schild, Gamer-Tag) */
                np_free(); np_setname = np_set = np_badobj = np_unload = 0; np_root = 1;
                g_fl.cam_set = 1;
                g_fl.eye[0] = KB.cx - 600.0f; g_fl.eye[1] = KB.cy; g_fl.eye[2] = KB.cz + 205.0f;
                g_fl.tgt[0] = KB.cx - 50.0f; g_fl.tgt[1] = KB.cy; g_fl.tgt[2] = KB.cz + 100.0f;
                np_step(0); CHK(g, KB.np_state == 1 && KB.np_ui && np_set == 0);
                np_step(0); CHK(g, KB.np_state == 1 && np_set == 0);                  /* Film-Knoten erst ab Bild 2 */
                np_step(0); CHK(g, KB.np_state == 2 && np_setname == 1 && np_set == 1 && np_badobj == 0);
                int found = 0;
                for (i = 0; i < NH_NAME_N; i++) found |= !strcmp(np_name, nh_names[i]);
                CHK(g, found && np_half > 40.0 && np_half < 200.0 && np_sc >= NP_MIN_SC - 1e-6 && np_sc <= 1.0); /* v67 */
                CHK(g, !strcmp(np_name, nh_names[KB.name])); /* v60: gleicher Name wie im Kampfvorgaben-Bildschirm */
                /* Kakashi genau vor der Kamera: Schild waagerecht in der Mitte, unter der Blase, ueber der Bildmitte */
                float bx, by;
                CHK(g, np_project(KB.icon, &bx, &by) && fabsf(bx - 960.0f) < 1.0f && fabsf((float)np_y - (by + NP_GAP)) < 0.01f);
                CHK(g, fabs(np_x - 960.0) < 1.0 && np_y > 100.0 && np_y < 540.0);
                printf("  Namensschild: '%s', Bildschirm (%.0f, %.0f), halbe Breite %.0f, Groesse %.2f\n", np_name, np_x, np_y, np_half, np_sc);
                /* rechts von der Blickrichtung (-y bei Blick +x) -> rechts auf dem Schirm */
                {   float q[3] = {KB.cx, KB.cy - 100.0f, KB.cz}, qx, qy;
                    CHK(g, np_project(q, &qx, &qy) && qx > 1100.0f); }
                np_step(1); CHK(g, np_x == NP_OFF && np_y == NP_OFF);          /* Menue offen */
                np_step(0); CHK(g, np_x != NP_OFF);
                g_fl.eye[0] = KB.cx + 600.0f; g_fl.tgt[0] = KB.cx + 1200.0f; /* Kamera schaut weg */
                np_step(0); CHK(g, np_x == NP_OFF);
                g_fl.eye[0] = KB.cx - 600.0f; g_fl.tgt[0] = KB.cx - 50.0f;
                KB.st = NBS_OUT; np_step(0); CHK(g, !KB.np_ui && np_unload == 1); KB.st = NBS_STAND; /* springt weg */
                np_root = 0; np_step(0); np_step(0); CHK(g, KB.np_state == 1);        /* Film noch nicht bereit */
                np_root = 1; np_step(0); CHK(g, KB.np_state == 2 && np_setname == 2);
                np_free(); CHK(g, np_unload == 2 && !KB.np_ui);
                np_root = 0; for (i = 0; i < 302; i++) np_step(0); CHK(g, KB.np_state == 9 && !KB.np_ui); /* nie da -> aus */
            }
            {   /* v60: Kampfvorgaben - Rang -> CPU-Staerke, Aufrufstellen, eigene Angaben */
                CHK(g, nb_cpu_level(1) == 0 && nb_cpu_level(4) == 0 && nb_cpu_level(5) == 1 && nb_cpu_level(37) == 9 &&
                       nb_cpu_level(40) == 9);
                static uint8_t dtui[0x60];
                int sv_terms = g_nb.terms, sv_name = g_nb.name, sv_rank = g_nb.rank;
                int sv_pick = g_nb.pick; g_nb.pick = g_nbs[0].pick; /* v64: Kakashi (Platz 1) */
                /* Aufrufstellen: call rel32 auf 0x72c5d0 */
                uintptr_t sites[8] = {RVA_PAL_RET_NUM1, RVA_PAL_RET_NUM2, RVA_LOOT_RET_EFF, RVA_DT_RET_TITLE, RVA_DT_RET_RANK, RVA_DT_RET_HIDEBONUS, RVA_DT_RET_COND,
                                      RVA_DT_RET_BCOND};
                for (i = 0; i < 8; i++) {
                    int32_t rel = (int32_t)(RVA_UI_INVOKE - sites[i]);
                    mem[sites[i] - 5] = 0xe8; memcpy(mem + sites[i] - 4, &rel, 4);
                    CHK(g, dt_site_ok(sites[i]));
                }
                mem[RVA_DT_RET_RANK - 5] = 0x90; CHK(g, !dt_site_ok(RVA_DT_RET_RANK)); mem[RVA_DT_RET_RANK - 5] = 0xe8;
                /* fremde Aufrufstelle: nichts */
                dt_calls[0] = 0; dt_set_n = 0;
                CHK(g, nh_ui_invoke(dtui, DT_TEST_PATH, DT_OBJ, mem + 0x123456) == 0 && !dt_calls[0] && !dt_set_n);
                /* anderer Modus: Original laeuft, nh_rank aus */
                g_nb.terms = 0;
                CHK(g, nh_ui_invoke(dtui, DT_TEST_PATH, DT_OBJ, mem + RVA_DT_RET_TITLE) == 0 && !dt_calls[0]);
                CHK(g, dt_set_n == 1 && dt_vis == 0 && !strcmp(dt_vis_obj, DT_RANK_OBJ));
                CHK(g, nh_ui_invoke(dtui, DT_TEST_PATH, DT_OBJ, mem + RVA_DT_RET_RANK) == 0 && dt_vis == 0);
                CHK(g, nh_ui_invoke(dtui, DT_TEST_PATH, DT_OBJ, mem + RVA_DT_RET_HIDEBONUS) == 0 && dt_set_n == 3);
                CHK(g, nh_ui_invoke(dtui, DT_TEST_PATH, DT_OBJ, mem + RVA_DT_RET_COND) == 0 && dt_set_n == 4 && !dt_calls[0]);
                CHK(g, nh_ui_invoke(dtui, DT_TEST_PATH, DT_OBJ, mem + RVA_DT_RET_BCOND) == 0 && !dt_calls[0]); /* v68 */
                /* Ninja Battle */
                g_nb.terms = 1; g_nb.name = 7; g_nb.rank = 23; dt_set_n = 0; dt_vis = -1;
                CHK(g, nh_ui_invoke(dtui, DT_TEST_PATH, DT_OBJ, mem + RVA_DT_RET_HIDEBONUS) == 0 && !dt_calls[0] && !dt_set_n);
                CHK(g, nh_ui_invoke(dtui, DT_TEST_PATH, DT_OBJ, mem + RVA_DT_RET_RANK) == 1 && !dt_calls[0]);
                CHK(g, nh_ui_invoke(dtui, DT_TEST_PATH, DT_OBJ, mem + RVA_DT_RET_TITLE) == 1 && !dt_calls[0]); /* v62 */
                CHK(g, nh_ui_invoke(dtui, DT_TEST_PATH, DT_OBJ, mem + RVA_DT_RET_BCOND) == 1 && !dt_calls[0]); /* v68 */
                int sv_eat = g_nb.eat; g_nb.eat = 1 | 4; /* v68: Nahrungspillen + Schnellrennpille */
                CHK(g, nh_ui_invoke(dtui, DT_TEST_PATH, DT_OBJ, mem + RVA_DT_RET_COND) == 0); /* fuellen, Original weiter */
                char want[2048];
                snprintf(want, sizeof want, "all_win|SetOpponentTitle('Besiege %s!');"
                         "all_win|SetupBattleCondition(0,'1. Nahrungspillen: <color red>Angriff</color> wird verst\303\244rkt');"
                         "all_win|SetupBattleCondition(1,'2. Schnellrennpille: <color red>Bewegungstempo</color> wird erh\303\266ht');"
                         "all_win|SetupBattleCondition(2,'');"
                         "all_win|SetupRewardConditions(0,'1 Kakashi Hatake Karte von 40','','card',false,false,'');"
                         "all_win|SetVisiblityBar(1,false);all_win|SetRankVisibility(false);nh_rank|setRank(23);"
                         "all_win|SetIcons(false,'%s','kks1','');",
                         nh_names[7], g_hub_chara == 47 ? "ssk1" : "unk1");
                if (strcmp(dt_calls, want)) printf("  erwartet: %s\n", want);
                CHK(g, !strcmp(dt_calls, want));
                CHK(g, dt_set_n == 1 && dt_vis == 1 && !strcmp(dt_vis_obj, DT_RANK_OBJ));
                printf("  Kampfvorgaben: %s\n", dt_calls);
                g_nb.eat = 0; dt_calls[0] = 0; nh_ui_invoke(dtui, DT_TEST_PATH, DT_OBJ, mem + RVA_DT_RET_COND);
                CHK(g, strstr(dt_calls, "SetupBattleCondition(0,'Keine');SetupBattleCondition(1,'')") ||
                       strstr(dt_calls, "SetupBattleCondition(0,'Keine');all_win|SetupBattleCondition(1,'')"));
                g_nb.eat = sv_eat;
                g_nb.rank = 0; dt_calls[0] = 0; nh_ui_invoke(dtui, DT_TEST_PATH, DT_OBJ, mem + RVA_DT_RET_COND);
                CHK(g, strstr(dt_calls, "nh_rank|setRank(1);") != NULL);            /* ungueltiger Rang -> 1 */
                g_nb.terms = sv_terms; g_nb.name = sv_name; g_nb.rank = sv_rank; g_nb.pick = sv_pick; dt_calls[0] = 0;
            }
            {   /* v62: Ninja-Werkzeuge im Kampf - Palette in die Kampf-Eigenschaften, Verbrauch, Sperre */
                static uint8_t bis[0x18 + 2 * 0x90], pa[0x600], pb[0x600];
                uint8_t *sv_p0 = g_nh_param[0], *sv_p1 = g_nh_param[1], *sv_set = *(uint8_t **)(mem + RVA_BTL_ITEM_SET);
                int sv_pal[NG_PAL], sv_inv[NH_ITEM_COUNT], sv_hooked = g_nbi_hooked;
                memcpy(sv_pal, g_pal, sizeof g_pal); memcpy(sv_inv, g_inv, sizeof g_inv);
                *(uint8_t **)(mem + RVA_BTL_ITEM_SET) = bis; g_nh_param[0] = pa; g_nh_param[1] = pb; g_nbi_hooked = 1;
                int w76 = inv_find("BATTLE_ITEM76"), w144 = inv_find("BATTLE_ITEM144");
                g_inv[w76] = 2; g_inv[w144] = 5; g_pal[0] = w76; g_pal[1] = -1; g_pal[2] = w144; g_pal[3] = -1;
                nbi_setup(pb);
                int32_t *ids = (int32_t *)(pb + NB_ITEM_IDS), *num = (int32_t *)(pb + NB_ITEM_NUM);
                CHK(g, ids[0] == (int32_t)nh_key_crc("BATTLE_ITEM76") && ids[2] == -1 && ids[1] == (int32_t)nh_key_crc("BATTLE_ITEM144") &&
                       ids[3] == -1 && num[0] == 2 && num[2] == 0 && num[1] == 5 && num[3] == 0); /* links -> Taste 2 */
                CHK(g, !memcmp(pa + NB_ITEM_IDS, pb + NB_ITEM_IDS, 32) && g_nbi.active && !g_nbi.empty);
                uint8_t *r0 = bis + 0x18, *r1 = bis + 0x18 + 0x90;
                float full = 100.0f, z = 0.0f, gv0;
                /* Gegner-Team und fremde Plaetze: nichts */
                memcpy(r1 + 0xc, &full, 4); CHK(g, !nh_item_gauge_zero(r1, 0) && g_nbi.used[0] == 0);
                /* Platz 0 zweimal benutzen (je mehrere Aufrufe, nur volle Leiste zaehlt) */
                for (int u = 0; u < 2; u++) {
                    memcpy(r0 + 0xc, &full, 4);
                    CHK(g, !nh_item_gauge_full(r0, 0) && !nh_item_gauge_add(r0, 0));          /* noch frei */
                    CHK(g, !nh_item_gauge_zero(r0, 0)); memcpy(r0 + 0xc, &z, 4);
                    CHK(g, !nh_item_gauge_zero(r0, 0));                                       /* Wiederholung */
                }
                CHK(g, g_nbi.used[0] == 2 && g_nbi.left[0] == 0);
                memcpy(r0 + 0xc, &full, 4);
                CHK(g, nh_item_gauge_full(r0, 0) == 1 && nh_item_gauge_add(r0, 0) == 1);       /* gesperrt */
                memcpy(&gv0, r0 + 0xc, 4); CHK(g, gv0 == 0.0f);
                memcpy(r0 + 8 * 1 + 0xc, &full, 4); CHK(g, !nh_item_gauge_zero(r0, 1) && g_nbi.used[1] == 1);
                CHK(g, !nh_item_gauge_add(r0, 1) && nh_item_gauge_add(r0, 2) == 1);            /* Platz 1 leer: gesperrt */
                nbi_finish("Test");
                CHK(g, g_inv[w76] == 0 && g_inv[w144] == 4 && g_pal[0] == -1 && g_pal[2] == w144 && !g_nbi.active);
                CHK(g, !nh_item_gauge_full(r0, 0));                                             /* nach dem Kampf frei */
                /* leere Palette: nicht -1 (sonst Standard-Set), Plaetze gesperrt */
                g_pal[2] = -1; memset(pb + NB_ITEM_IDS, 0, 32);
                nbi_setup(pb);
                CHK(g, ids[0] == NB_ITEM_NONE && ids[1] == -1 && ids[2] == -1 && ids[3] == -1 && g_nbi.empty);
                CHK(g, nh_item_gauge_full(r0, 0) == 1 && nh_item_gauge_full(r0, 3) == 1 && !nh_item_gauge_zero(r0, 0));
                nbi_finish("Test leer"); CHK(g, g_inv[w144] == 4);
                /* ohne Haken: nichts schreiben (Standard-Set) */
                g_nbi_hooked = 0; memset(pb + NB_ITEM_IDS, 0x55, 32); nbi_setup(pb);
                CHK(g, ids[0] == 0x55555555 && !g_nbi.active);
                printf("  Werkzeuge im Kampf: Kennung Wundsalbe %08x, Verbrauch/Sperre/Speichern ok\n", (unsigned)nh_key_crc("BATTLE_ITEM76"));
                g_nbi_hooked = sv_hooked; g_nh_param[0] = sv_p0; g_nh_param[1] = sv_p1;
                *(uint8_t **)(mem + RVA_BTL_ITEM_SET) = sv_set;
                memcpy(g_pal, sv_pal, sizeof g_pal); memcpy(g_inv, sv_inv, sizeof g_inv); memset(&g_nbi, 0, sizeof g_nbi);
            }
            {   /* v61/v64: Pool, Wuerfeln (nie die eigene Figur, nie doppelt), Laden/Entladen je Platz */
                static NbSlot sv_s1;
                memcpy(&sv_s1, &g_nbs[1], sizeof sv_s1);
                int k2 = pool_index("2kks"), kt = pool_index("1tmr"), kn = pool_index("1nrt"), dup = 0, sv_force = g_nb_force;
                CHK(g, NB_POOL_N >= 60 && k2 >= 0 && kt >= 0 && kn >= 0 && nb_pool[k2].id == 18 &&
                       !strcmp(nb_pool[k2].name, "Kakashi Hatake") && !nb_pool[k2].extra);
                CHK(g, nb_pool[kt].extra && !strcmp(nb_pool[kt].extra, "data/spc/1tmracc1.xfbin"));
                CHK(g, nb_pool[k2].jump == 7); /* v65: Kakashi springt/landet mit Storm-4-Animationen (v66 in bod1r) */
                for (i = 0; i < NB_POOL_N; i++)
                    for (int j = i + 1; j < NB_POOL_N; j++) dup += !strcmp(nb_pool[i].code, nb_pool[j].code);
                CHK(g, dup == 0);
                /* Wuerfeln: nie die Hub-Figur 1nrt, nie Kakashi (steht auf Platz 1), verschiedene Figuren */
                g_nb_force = -1; int same = 0, seen[NB_POOL_N] = {0}, kinds = 0;
                for (i = 0; i < 60; i++) {
                    memset(&g_nbs[1], 0, sizeof g_nbs[1]);
                    CHK(g, nbs_pick(1));
                    same += !strcmp(g_nbs[1].code, g_hub_code) || !strcmp(g_nbs[1].code, "2kks");
                    if (!seen[g_nbs[1].pick - 1]++) kinds++;
                }
                CHK(g, same == 0 && kinds > 5 && !strcmp(g_hub_code, "1nrt"));
                printf("  Pool: %d Figuren, 60 Wuerfe -> %d verschiedene, nie %s/2kks\n", NB_POOL_N, kinds, g_hub_code);
                g_nb_force = k2; memset(&g_nbs[1], 0, sizeof g_nbs[1]);
                CHK(g, nbs_pick(1) && strcmp(g_nbs[1].code, "2kks")); /* erzwungen, aber belegt -> andere Figur */
                /* Laden: Temari mit Faecher-Datei */
                memset(&g_nbs[1], 0, sizeof g_nbs[1]); g_nb_force = kt;
                res_load_n = res_unload_n = 0; res_loads[0] = res_unloads[0] = 0; res_ready = 0;
                CHK(g, nbs_pick(1) && nbs_load(1) && res_load_n == 3 && g_nbs[1].npath == 3 && !strcmp(g_nbs[1].code, "1tmr"));
                CHK(g, !strcmp(res_loads, "data/spc/1tmrbod1.xfbin;data/rpg/1tmrbod1r.xfbin;data/spc/1tmracc1.xfbin;"));
                CHK(g, !strcmp(g_nbs[1].chunk, "1tmrbod1") && nb_pool[g_nbs[1].pick - 1].id == 104 &&
                       !strcmp(nb_pool[g_nbs[1].pick - 1].name, "Temari"));
                CHK(g, !nbs_loaded(1)); res_ready = 1; CHK(g, nbs_loaded(1));
                /* frei: entladen, Pause */
                nbs_free(1, 77, "Test");
                CHK(g, res_unload_n == 3 && g_nbs[1].st == NBS_FREE && g_nbs[1].t == 77 && !g_nbs[1].npath && !g_nbs[1].pick);
                CHK(g, !strcmp(res_unloads, "data/spc/1tmrbod1.xfbin;data/rpg/1tmrbod1r.xfbin;data/spc/1tmracc1.xfbin;"));
                memcpy(&g_nbs[1], &sv_s1, sizeof sv_s1); g_nb_force = sv_force;
                res_ready = 1; res_load_n = res_unload_n = 0; res_loads[0] = res_unloads[0] = 0;
                KB.np_state = 0; np_root = 1;
            }
            /* nicht durch Kakashi hindurch (60 cm) */
            CHK(g, nb_blocks(-150.0f, 1700.0f, -195.0f, 1700.0f) && !nb_blocks(-150.0f, 1700.0f, -185.0f, 1700.0f));
            CHK(g, !nb_blocks(-200.0f, 1700.0f, -195.0f, 1700.0f));
            NB_AT(-100.0f, 1700.0f, 180.0f); g_fl.cam_yaw = 180.0f;
            pad_ly = 32767;
            for (i = 0; i < 40; i++) DEMO_UPD();
            pad_ly = 0; DEMO_UPD();
            d = hypotf(g_fl.x + 250.0f, g_fl.y - 1700.0f);
            printf("  auf Kakashi zu gelaufen: (%.0f, %.0f, %.0f), Abstand %.1f\n", g_fl.x, g_fl.y, g_fl.z, d);
            CHK(g, d >= NB_BODY_R && d < NB_BODY_R + 25.0f && g_nb.state == NB_IDLE);
            /* kein Gespraech: zu weit, abgewandt, A schon gehalten */
            dc0 = dlg_ctor; df0 = dlg_free;
            NB_AT(50.0f, 1700.0f, 180.0f); pad_btn = 0x1000; DEMO_UPD(); pad_btn = 0; DEMO_UPD();
            CHK(g, dlg_ctor == dc0 && g_nb.state == NB_IDLE);
            NB_AT(-150.0f, 1700.0f, 0.0f); pad_btn = 0x1000; DEMO_UPD(); pad_btn = 0; DEMO_UPD();
            CHK(g, dlg_ctor == dc0 && g_nb.state == NB_IDLE);
            NB_AT(50.0f, 1700.0f, 180.0f); pad_btn = 0x1000; DEMO_UPD();
            NB_AT(-150.0f, 1720.0f, 160.0f); DEMO_UPD(); DEMO_UPD();
            CHK(g, dlg_ctor == dc0 && g_nb.state == NB_IDLE);
            pad_btn = 0; DEMO_UPD();
            /* A: Ja/Nein, beide wenden sich einander zu */
            NB_AT(-150.0f, 1720.0f, 160.0f); DEMO_UPD();
            pad_btn = 0x1000; DEMO_UPD(); pad_btn = 0;
            want = atan2f(1700.0f - g_fl.y, -250.0f - g_fl.x) * 180.0f / FL_PI;
            printf("  angesprochen: Fenster \"%s\", Figur-Blick %.1f (Soll %.1f), Kakashi-Blick %.1f\n", dlg_msg, g_fl.yaw, want, nb_dir);
            CHK(g, dlg_ctor == dc0 + 1 && !strcmp(dlg_msg, "nh_nb_ask") && g_nb.state == NB_ASK && g_nb.dlg);
            CHK(g, g_msg_scope == NH_MSG_BATTLE && !strcmp(msg_txt("nh_nb_ask"), "Herausforderung annehmen?"));
            CHK(g, fabsf(fl_angdiff(g_fl.yaw, want)) < 0.01f && fabsf(fl_angdiff(dir_rz, want)) < 0.01f);
            CHK(g, fabsf(fl_angdiff(nb_dir, want + 180.0f)) < 0.01f);
            nx1 = g_fl.x; ny1 = g_fl.y;
            pad_ly = 32767; DEMO_UPD(); DEMO_UPD(); pad_ly = 0;
            CHK(g, g_fl.x == nx1 && g_fl.y == ny1 && g_nb.state == NB_ASK);               /* Fenster offen: Figur steht */
            *(int32_t *)(g_nb.dlg + 0x1d0) = 1; *(int32_t *)(g_nb.dlg + 0x1d4) = 3; DEMO_UPD();     /* Nein */
            CHK(g, g_nb.state == NB_IDLE && !g_nb.dlg && dlg_free == df0 + 1 && g_msg_scope == 0 && !g_fl.leaving && !g_nb.pending);
            CHK(g, !strcmp(msg_txt("nh_nb_ask"), ""));
            pad_btn = 0x1000; DEMO_UPD(); pad_btn = 0;
            CHK(g, g_nb.state == NB_ASK && dlg_ctor == dc0 + 2);
            *(int32_t *)(g_nb.dlg + 0x1d0) = -1; *(int32_t *)(g_nb.dlg + 0x1d4) = 3; DEMO_UPD();    /* Zurueck */
            CHK(g, g_nb.state == NB_IDLE && !g_fl.leaving && dlg_free == df0 + 2);
            {   /* v85: Reise-NPC (Konoha-Wache) an der letzten Stelle aus Log v84 */
                int c0 = cap_n, cc0 = cap_close_n, cd0 = cap_del_n;
                CHK(g, g_tv.made && tv_new_n >= 1 && tv_bad == 0 && tv_rot_n > 0);
                NB_AT(TV_X - 150.0f, TV_Y, 0.0f); DEMO_UPD();
                pad_btn = 0x1000; DEMO_UPD(); pad_btn = 0;
                printf("  Wache angesprochen: Fenster \"%s\", Text '%s', Wache-Drehung %.0f, Figur-Blick %.0f\n", dlg_msg,
                       msg_txt("nh_tv_ask"), tv_rz, g_fl.yaw);
                CHK(g, g_tv.state == TV_ASK && !strcmp(dlg_msg, "nh_tv_ask") && g_msg_scope == NH_MSG_TRAVEL);
                CHK(g, !strcmp(msg_txt("nh_tv_ask"), "M\303\266chtest du reisen?") && g_nb.state == NB_IDLE);
                CHK(g, fabsf(fl_angdiff(g_fl.yaw, 0.0f)) < 0.01f && fabsf(fl_angdiff(tv_rz - 90.0f, 180.0f)) < 0.01f);
                nx1 = g_fl.x; ny1 = g_fl.y;
                pad_ly = 32767; DEMO_UPD(); DEMO_UPD(); pad_ly = 0;
                CHK(g, g_fl.x == nx1 && g_fl.y == ny1 && g_tv.state == TV_ASK);         /* Fenster offen: Figur steht */
                *(int32_t *)(g_tv.dlg + 0x1d0) = 1; *(int32_t *)(g_tv.dlg + 0x1d4) = 3; DEMO_UPD();   /* Nein */
                CHK(g, g_tv.state == TV_IDLE && !g_tv.dlg && g_msg_scope == 0 && cap_n == c0);
                DEMO_UPD();                                                              /* A losgelassen */
                pad_btn = 0x1000; DEMO_UPD(); pad_btn = 0;
                CHK(g, g_tv.state == TV_ASK);
                if (!g_tv.dlg) { printf("  Wache: kein Fenster - Abbruch\n"); return 1; }
                win_closed = 0;
                *(int32_t *)(g_tv.dlg + 0x1d0) = 0; *(int32_t *)(g_tv.dlg + 0x1d4) = 3; DEMO_UPD();   /* Ja */
                CHK(g, g_tv.state == TV_CAP && cap_n == c0 + 1 && !strcmp(cap_key, "nh_tv_soon") && g_msg_scope == NH_MSG_TRAVEL);
                CHK(g, !strcmp(msg_txt("nh_tv_soon"), "Reisen ist bald m\303\266glich. Komm sp\303\244ter wieder!"));
                pad_btn = 0x1000; DEMO_UPD(); pad_btn = 0;                                /* zu frueh: bleibt */
                CHK(g, g_tv.state == TV_CAP && cap_close_n == cc0);
                for (i = 0; i < SH_CAP_MIN; i++) DEMO_UPD();
                pad_btn = 0x1000; DEMO_UPD(); pad_btn = 0;
                CHK(g, cap_close_n == cc0 + 1);
                win_closed = 1; DEMO_UPD(); win_closed = 0;
                CHK(g, g_tv.state == TV_IDLE && cap_del_n == cd0 + 1 && g_msg_scope == 0 && !g_sh.cap);
                CHK(g, nb_blocks(TV_X - 100.0f, TV_Y, TV_X - 40.0f, TV_Y) && !nb_blocks(TV_X - 40.0f, TV_Y, TV_X - 100.0f, TV_Y));
                printf("  v85 Reise-NPC: Ja/Nein, Sprechfenster, Kollision ok\n");
                NB_AT(-150.0f, 1720.0f, 160.0f); DEMO_UPD();
                dc0 += 2; df0 += 2; /* zwei Ja/Nein-Fenster der Wache */
            }
            /* Ja: Stelle merken, Musik aus, ausblenden, nach 32 Bildern 0x14a -> End */
            fd0 = fade_n; sb0 = bgm_stop_n;
            pad_btn = 0x1000; DEMO_UPD(); pad_btn = 0;
            *(int32_t *)(g_nb.dlg + 0x1d0) = 0; *(int32_t *)(g_nb.dlg + 0x1d4) = 3; DEMO_UPD();
            CHK(g, g_nb.state == NB_GO && g_nb.pending == 1 && g_fl.leaving && fade_n == fd0 + 1 && fade_frames == 30);
            CHK(g, bgm_stop_n == sb0 + 1 && g_msg_scope == 0 && !g_nb.dlg && dlg_free == df0 + 3);
            CHK(g, g_nb.x == g_fl.x && g_nb.y == g_fl.y && g_nb.z == g_fl.z && g_nb.yaw == g_fl.yaw && g_nb.cam_yaw == g_fl.cam_yaw);
            *(int *)(demo_scene + 0x128 + 0x54) = 0; *(int *)(demo_scene + 0x128 + 0x64) = 0;
            for (i = 0; i < 31; i++) DEMO_UPD();
            CHK(g, *(int *)(demo_scene + 0x128 + 0x54) == 0);
            DEMO_UPD();
            CHK(g, *(int *)(demo_scene + 0x128 + 0x54) == 2 && *(int *)(demo_scene + 0x128 + 0x64) == 1);
            /* 0x14a schliesst sich selbst (Test v54: kein Update mehr im End-Zustand) -> 0x3 Betreten: Hub-Oberflaeche frei
               (v55: Minimap, Lebensanzeige, Startmenue blieben in v54 im Kampf liegen), NICHT ins Hauptmenue */
            cl0 = clear_n;
            printf("  vor dem Kampf: Minimap %p, Lebensanzeige Zustand %d, Startmenue %p\n", (void *)g_mm.ui, g_hud.state, (void *)g_st.obj);
            CHK(g, g_mm.ui != NULL);                                                   /* Lebensanzeige ist im Test hier nicht aufgebaut */
            rm0 = removed_count;
            onenter(2, SCENE_DEMO, 0);
            CHK(g, onenter_ran == 0 && g_nb.pending == 2 && back_id == -1 && g_nh_stage == NH_DEMO && removed_count == rm0 + 1);
            CHK(g, !g_area_push && !g_mm.ui && g_hud.state == 0 && !g_st.obj && !g_nb.dlg && clear_n == cl0);
            /* 0x3 Update: Kampf anfordern */
            *(uint8_t ***)scm = (uint8_t **)sc_vt;
            put_jmp(mem + RVA_BP_LOOKUP, (void *)f_bp_lookup); put_jmp(mem + RVA_BP_TO_PARAM, (void *)f_bp_to_param);
            put_jmp(mem + RVA_TEAM_SLOT_SET, (void *)f_slot); put_jmp(mem + RVA_DEMO_INST_FREE, (void *)f_inst_free);
            put_jmp(mem + RVA_SCENE_REQ_CLEAR, (void *)f_req_clear); put_jmp(mem + RVA_SCENE_REQ_ALLOC, (void *)f_req_alloc);
            put_jmp(mem + RVA_SCENE_REQ_CTOR, (void *)f_req_ctor); put_jmp(mem + RVA_SCENE_REQ_PARAM, (void *)f_req_param);
            put_jmp(mem + RVA_SCENE_INDEX, (void *)f_scene_index); put_jmp(mem + RVA_SPARAM_CTOR, (void *)f_sparam_ctor);
            *(const char **)(bp_entry + 0x60) = bp_m1; *(const char **)(bp_entry + 0x68) = bp_m2; *(const char **)(bp_entry + 0x70) = bp_m3;
            sc0 = g_nh_sel_costume;
            /* v55: 0x3 hat den ccSurvivalManager angelegt; Haken vor dem 0x3-Finalize (Original-Prolog + ret) */
            static uint8_t fake_surv[0x1b8], fake_surv2[0x1b8];
            uint8_t **survp = (uint8_t **)(mem + RVA_SURVIVAL_MGR_PTR);
            *survp = fake_surv;
            memcpy(mem + RVA_BMS_STATE_FINALIZE, "\x48\x89\x5c\x24\x10\xc3", 6);
            g_nb_fin_hooked = 0; nb_surv_hide(); CHK(g, *survp == fake_surv && !g_nb.surv); /* ohne Haken: nichts ausblenden */
            static const uint8_t O_FIN[5] = {0x48, 0x89, 0x5c, 0x24, 0x10};
            g_nb_fin_hooked = hook_prefix(RVA_BMS_STATE_FINALIZE, O_FIN, 5, (void *)nh_bms_finalize, "T 0x3-Abbau");
            CHK(g, g_nb_fin_hooked);
            g_nb.rank = 23; /* v60: Rangstufe 6 -> CPU-Staerke 5 */
            ((Fn)(mem + RVA_BMS_UPDATE))((long long)scene, 0, 0, 0);
            bp1 = g_nh_param[1];
            CHK(g, g_nb.terms == 1);
            CHK(g, *survp == NULL && g_nb.surv == fake_surv);                         /* Kampf ohne Survival-Verwalter */
            CHK(g, g_nh_stage == NH_BATTLE && g_nb.pending == 3 && bp_lookup_n == 1 && !strcmp(bp_name, "BATTLE_SURVIVAL_17"));
            CHK(g, bp_param_n == 1 && bp_missions == 2 && g_nh_param[0] && bp1);
            if (bp1) {
                printf("  advBtlSelParam: Zeit %d, Stage %08x (STAGE_SD62A %08x), Typ %d, Spieler %d/%d, Gegner %d, Unterstuetzer %d %d %d %d\n",
                       *(int32_t *)bp1, *(uint32_t *)(bp1 + 0x590), nh_stage_id("STAGE_SD62A"), *(int32_t *)(bp1 + 0x594),
                       *(int32_t *)(bp1 + 0xF0), *(int32_t *)(bp1 + 0xF4), *(int32_t *)(bp1 + 0x340), *(int32_t *)(bp1 + 0xF0 + 0x70),
                       *(int32_t *)(bp1 + 0xF0 + 0xE0), *(int32_t *)(bp1 + 0x340 + 0x70), *(int32_t *)(bp1 + 0x340 + 0xE0));
                CHK(g, *(int32_t *)bp1 == -1 && *(uint32_t *)(bp1 + 0x590) == nh_stage_id("STAGE_SD62A") && nh_stage_id("STAGE_SD62A") != 0);
                CHK(g, *(int32_t *)(bp1 + 0x594) == 3 && *(int32_t *)(bp1 + 0x5a4) == 5); /* v60: Vorlage 4 -> Rang 23 */
                CHK(g, slot_n == 6 && g_hub_chara == 46);
                CHK(g, slot_is(0, bp1 + 0xF0, 0, g_hub_chara, 0, g_hub_costume, -1, 100) && slot_is(1, bp1 + 0xF0, 1, 0, 1, 0, -1, 101));
                CHK(g, slot_is(2, bp1 + 0xF0, 2, 0, 2, 0, -1, 102) && slot_is(3, bp1 + 0x340, 0, 18, 10, 0, 35, 110));
                /* v70: Rang 23 = Rangstufe 6 -> ein Hilfscharakter (zufaellig, nicht der Gegner) */
                int hc = *(int32_t *)(bp1 + 0x340 + 0x70);
                CHK(g, hc != 0 && hc != 18 && slot_is(4, bp1 + 0x340, 1, hc, 11, 0, 35, 111) && slot_is(5, bp1 + 0x340, 2, 0, 12, 0, 35, 112));
                CHK(g, *(int32_t *)(bp1 + 0xF0) == 46 && *(int32_t *)(bp1 + 0x340) == 18 && *(int32_t *)(bp1 + 0x340 + 0xE0) == 0);
            }
            CHK(g, inst_free_n == 1 && inst_player == skip_d && sc_lock_n == 1 && sc_unlock_n == 1 && req_clear_n == 1);
            CHK(g, req_alloc_n == 1 && req_ctor_n == 1 && req_param_n == 1 && req_id == 0x15c && *(void **)(scm + 0x48) == req_obj);
            CHK(g, sparam_n == 1 && req_prm && *(void **)req_prm == (void *)(mem + 0x17742c0));
            CHK(g, req_prm && *(int32_t *)((uint8_t *)req_prm + 0x18) == -1 && *(int32_t *)((uint8_t *)req_prm + 0x24) == 1);
            ((Fn)(mem + RVA_BMS_UPDATE))((long long)scene, 0, 0, 0);                    /* naechstes Bild: kein zweiter Auftrag */
            CHK(g, req_param_n == 1 && bp_lookup_n == 1 && g_nh_stage == NH_BATTLE);
            CHK(g, ((Fn)(mem + RVA_SCENE_CHANGE))(0, 0x15d, 0, 0) == 0x15d && g_nh_stage == NH_BATTLE); /* Kampf-Szenen unveraendert */
            /* 0x3 Betreten nach dem Kampf (POP von 0x15c): Eigenschaften weg, Hintergrund aus, Hub an derselben Stelle */
            memset(bres, 0, sizeof bres);
            *(int *)(bres + 8) = 2; *(int *)(bres + 0xc) = 0x15c; *(int *)(bres + 0x18) = 1; *(int *)(bres + 0x1c) = 2;
            *(int *)(bres + 0x28) = 1; g_kp = 1300; /* v64: Sieg gegen Rang 23 (Rangstufe 6) -> +60+15*6 */
            CHK(g, g_bh.on == g_bh_hooked);
            bg_vis = 1; rm0 = removed_count; load_type = -1; onenter_ran = 0;
            ((Fn)(mem + RVA_BMS_ONENTER))((long long)scene, (long long)bres, 0, 0);
            CHK(g, onenter_ran == 0 && g_nh_stage == NH_DEMO && !g_nh_param[0] && !g_nh_param[1] && removed_count == rm0 + 2);
            CHK(g, g_nh_sel_costume == sc0 && bg_vis == 0 && load_type == 4 && g_area_push && g_area == AREA_KONOHA && g_area_door);
            CHK(g, g_nb.fought && g_nb.resume && !g_nb.pending && g_nb.state == NB_IDLE && KB.fought && g_nb.slot == 0);
            CHK(g, !g_nb.terms); /* v60 */
            CHK(g, g_kp == 1450 && count_lines("kp=1450") == 1 && !g_bh.on); /* v64 */
            CHK(g, *survp == fake_surv && !g_nb.surv);                                  /* v55: Verwalter zurueck */
            /* v55: 0x3 wird waehrend des Kampfs abgebaut -> Finalize-Haken schreibt ihn vorher zurueck */
            g_nb.surv = fake_surv; *survp = NULL;
            ((Fn)(mem + RVA_BMS_STATE_FINALIZE))(0, 0, 0, 0);
            CHK(g, *survp == fake_surv && !g_nb.surv);
            ((Fn)(mem + RVA_BMS_STATE_FINALIZE))(0, 0, 0, 0);                           /* ohne Ausblenden: nichts */
            CHK(g, *survp == fake_surv);
            g_nb.surv = fake_surv2;                                                        /* schon neu angelegt: nicht ueberschreiben */
            nb_surv_restore("Test");
            CHK(g, *survp == fake_surv && !g_nb.surv);
            ins1 = str_inserted; cr0 = nb_create_n; pl0 = bgm_play_n;
            ((Fn)(mem + RVA_BMS_UPDATE))((long long)scene, 0, 0, 0);
            CHK(g, !g_area_push && str_inserted == ins1 + 1 && !strcmp(str_val, "nh_hub_1nrt") && g_nh_stage == NH_DEMO && !g_demo_end_sent);
            *(int *)(demo_scene + 0x128 + 0x50) = 0; DEMO_UPD();
            CHK(g, g_fl.x == g_nb.x && g_fl.y == g_nb.y && g_fl.z == g_nb.z && g_fl.yaw == g_nb.yaw && g_fl.cam_yaw == g_nb.cam_yaw);
            *(int *)(demo_scene + 0x128 + 0x50) = 1;
            for (i = 0; i < 80; i++) DEMO_UPD();
            printf("  zurueck aus dem Kampf: Figur (%.0f, %.0f, %.0f) Blick %.0f (gemerkt (%.0f, %.0f, %.0f) %.0f)\n",
                   mv_x, mv_y, mv_z, dir_rz, g_nb.x, g_nb.y, g_nb.z, g_nb.yaw);
            CHK(g, g_fl.active && !g_nb.resume && nb_create_n == cr0 && KB.st == NBS_FREE && bgm_play_n == pl0 + 1 && g_bgm.on);
            CHK(g, res_unload_n == 2); /* v64: bekaempfter Kakashi entladen */
            CHK(g, fabsf(mv_x - g_nb.x) < 0.01f && fabsf(mv_y - g_nb.y) < 0.01f && fabsf(fl_angdiff(dir_rz, g_nb.yaw)) < 0.01f);
            NB_AT(-150.0f, 1700.0f, 180.0f); DEMO_UPD();
            pad_btn = 0x1000; DEMO_UPD(); pad_btn = 0; DEMO_UPD();
            CHK(g, dlg_ctor == dc0 + 3 && g_nb.state == NB_IDLE);                        /* Kakashi ist weg */
            /* Kampf startet nicht (Vorlage fehlt / nicht uebernommen / 0x15c schon da) -> zurueck in den Hub */
            rq0 = req_param_n;
            for (int k = 0; k < 3; k++) {
                bp_fail = k == 0; bp_param_fail = k == 1; sc_index_ret = k == 2 ? 2 : -1;
                g_nb.pending = 2; load_type = -1; rm0 = removed_count;
                ((Fn)(mem + RVA_BMS_UPDATE))((long long)scene, 0, 0, 0);
                CHK(g, g_nh_stage == NH_DEMO && !g_nb.pending && g_nb.resume && g_area_push && load_type == 4 && req_param_n == rq0);
                CHK(g, !g_nh_param[0] && !g_nh_param[1] && removed_count == rm0 + (k == 1 ? 2 : 0));
                ins1 = str_inserted;
                ((Fn)(mem + RVA_BMS_UPDATE))((long long)scene, 0, 0, 0);
                CHK(g, str_inserted == ins1 + 1 && !g_area_push && g_nh_stage == NH_DEMO);
                CHK(g, *survp == fake_surv && !g_nb.surv);
            }
            bp_fail = 0; bp_param_fail = 0; sc_index_ret = -1;
            g_nb.resume = 0;
            stop0 = bgm_stop_n;
#undef NB_AT
#undef KB
            printf("  Ninja Battle: %d\n", g); ok &= g;
        }
        {   /* v64: bis zu 5 Herausforderer springen nahe beim Spieler ein (nicht davor), 30 s -> weg, 5 s -> neuer */
            int g = 1, fr, s2, maxlive = 0, arrivals = 0, leaves = 0, badspot = 0, dupl = 0, first_in = -1, first_out = -1;
            int next_in_after_out = -1, cr0 = nb_create_n, dc0 = del_cast_n, da0 = del_anm_n, prev[NB_MAX];
            float gz = 0.0f, ox = 0.0f, oy = 0.0f, nx2 = 0.0f, ny2 = 0.0f;
            printf("--- 11. v64 bis zu 5 Herausforderer\n");
            nbs_reset_all("Test"); g_nb_max = NB_MAX; g_nb_force = -1; res_ready = 1; g_nb_pause = 0;
            g_fl.x = 0.0f; g_fl.y = 2500.0f; g_fl.yaw = 90.0f; CHK(g, col_ground(0.0f, 2500.0f, 300.0f, &gz)); g_fl.z = gz;
            g_fl.active = 1; g_fl.leaving = 0; g_nb.state = NB_IDLE; castfind_ok = 1; fx_create_n = 0; fx_bad = 0;
            for (s2 = 0; s2 < NB_MAX; s2++) prev[s2] = NBS_FREE;
            for (fr = 0; fr < 60 * 75; fr++) {
                nb_world_step();
                int live = 0;
                for (s2 = 0; s2 < NB_MAX; s2++) {
                    NbSlot *b = &g_nbs[s2];
                    live += b->st >= NBS_IN && b->st <= NBS_OUT;
                    if (b->st == NBS_IN && prev[s2] != NBS_IN) {
                        float dx = b->cx - g_fl.x, dy = b->cy - g_fl.y, d = sqrtf(dx * dx + dy * dy);
                        float a = fabsf(fl_angdiff(atan2f(dy, dx) * 180.0f / FL_PI, g_fl.yaw));
                        badspot += d < NB_NEAR_MIN - 1 || d > NB_NEAR_MAX + 1 || a < NB_FRONT_ANG - 0.5f || fabsf(b->cz - g_fl.z) > 150.0f;
                        for (int j = 0; j < NB_MAX; j++)
                            if (j != s2 && g_nbs[j].pick && g_nbs[j].st != NBS_FREE && !strcmp(g_nbs[j].code, b->code)) dupl++;
                        dupl += !strcmp(b->code, g_hub_code);
                        arrivals++;
                        if (first_in < 0) first_in = fr;
                        if (first_out >= 0 && s2 == 0 && next_in_after_out < 0) { next_in_after_out = fr; nx2 = b->cx; ny2 = b->cy; }
                        if (s2 == 0 && first_out < 0) { ox = b->cx; oy = b->cy; }
                    }
                    if (b->st == NBS_OUT && prev[s2] != NBS_OUT) { leaves++; if (s2 == 0 && first_out < 0) first_out = fr; }
                    prev[s2] = b->st;
                }
                if (live > maxlive) maxlive = live;
            }
            printf("  75 s: %d eingesprungen, %d weggesprungen, hoechstens %d gleichzeitig, erster nach %.1f s, Platz 1 weg nach %.1f s, "
                   "neuer nach %.1f s an (%.0f, %.0f) statt (%.0f, %.0f)\n", arrivals, leaves, maxlive, first_in / 60.0,
                   first_out / 60.0, next_in_after_out / 60.0, nx2, ny2, ox, oy);
            CHK(g, maxlive == NB_MAX && badspot == 0 && dupl == 0 && fx_bad == 0);
            CHK(g, first_in >= NB_FIRST_S * 60 && first_in < NB_FIRST_S * 60 + 10);
            CHK(g, first_out > first_in + NB_STAY_S * 60 && first_out < first_in + NB_STAY_S * 60 + 120);
            CHK(g, next_in_after_out > first_out + NB_OUT_FR + NB_GONE_FR + NB_GAP_S * 60 - 5 &&
                   next_in_after_out < first_out + NB_OUT_FR + NB_GONE_FR + NB_GAP_S * 60 + 10);
            {   int flying = 0; for (s2 = 0; s2 < NB_MAX; s2++) flying += g_nbs[s2].st == NBS_OUT;
                CHK(g, leaves >= NB_MAX && arrivals >= NB_MAX + 2 && del_cast_n - dc0 == leaves - flying); }
            CHK(g, del_anm_n - da0 >= 5 * (del_cast_n - dc0) && nb_create_n - cr0 == arrivals);
            CHK(g, next_in_after_out > 0 && hypotf(nx2 - ox, ny2 - oy) > 1.0f); /* anderer Ort */
            {   /* Fall und Landung: Kakashi mit Sprung-Animationen */
                nbs_reset_all("Test"); g_nb_force = pool_index("2kks"); g_nb_max = 1; nb_motion_args[0] = 0;
                for (fr = 0; fr < 600 && g_nbs[0].st != NBS_IN; fr++) nb_world_step();
                CHK(g, g_nbs[0].st == NBS_IN && !strcmp(nb_motion_args, "data/rpg/2kksbod1r.xfbin|2kksjmp1|0"));
                CHK(g, fabsf(g_nbs[0].z - (g_nbs[0].cz + NB_JUMP_H)) < 0.01f);
                for (fr = 0; fr < 100 && g_nbs[0].st == NBS_IN; fr++) nb_world_step();
                CHK(g, g_nbs[0].st == NBS_LAND && g_nbs[0].z == g_nbs[0].cz && nb_mv[2] == g_nbs[0].cz && fr > 20 && fr < 35);
                CHK(g, !strcmp(nb_motion_args, "data/rpg/2kksbod1r.xfbin|2kkslan0|2"));
                for (fr = 0; fr < 100 && g_nbs[0].st == NBS_LAND; fr++) nb_world_step();
                CHK(g, g_nbs[0].st == NBS_STAND && !strcmp(nb_motion_args, "data/rpg/2kksbod1r.xfbin|2kksnut0|6"));
                /* Menue offen: Uhr steht */
                int st0 = g_nbs[0].stay; g_nb_pause = 1; nb_world_step(); CHK(g, g_nbs[0].stay == st0); g_nb_pause = 0;
                nb_world_step(); CHK(g, g_nbs[0].stay == st0 + 1);
                /* Weg: Absprung, vom Spieler weg nach oben */
                g_nbs[0].stay = NB_STAY_S * NB_FPS; nb_world_step();
                CHK(g, g_nbs[0].st == NBS_OUT && !strcmp(nb_motion_args, "data/rpg/2kksbod1r.xfbin|2kksjmp0|2"));
                float d0 = hypotf(g_nbs[0].cx - g_fl.x, g_nbs[0].cy - g_fl.y);
                for (fr = 0; fr < 20; fr++) nb_world_step();
                CHK(g, hypotf(g_nbs[0].cx - g_fl.x, g_nbs[0].cy - g_fl.y) > d0 + 100.0f && g_nbs[0].z > g_nbs[0].cz + 100.0f);
                res_unload_n = 0;
                for (fr = 0; fr < 200 && g_nbs[0].st != NBS_FREE; fr++) nb_world_step();
                CHK(g, g_nbs[0].st == NBS_FREE && res_unload_n == 2 && g_nbs[0].t == NB_GAP_S * NB_FPS);
                /* Laden misslingt (20 s) -> frei */
                res_ready = 0; g_nbs[0].t = 0; nb_world_step(); CHK(g, g_nbs[0].st == NBS_LOAD);
                for (fr = 0; fr < NB_LOAD_WAIT; fr++) nb_world_step();
                CHK(g, g_nbs[0].st == NBS_FREE && g_nbs[0].t == NB_GAP_S * NB_FPS); res_ready = 1;
            }
            {   /* neue Hub-Szene: stehende wieder an derselben Stelle, springende weg */
                nbs_reset_all("Test"); g_nb_max = NB_MAX; g_nb_force = -1;
                for (fr = 0; fr < 60 * 40; fr++) nb_world_step();
                int standing = 0, others = 0; float sx[NB_MAX], sy[NB_MAX];
                for (s2 = 0; s2 < NB_MAX; s2++) { standing += g_nbs[s2].st == NBS_STAND; sx[s2] = g_nbs[s2].cx; sy[s2] = g_nbs[s2].cy; }
                for (s2 = 0; s2 < NB_MAX; s2++) others += g_nbs[s2].st != NBS_STAND && g_nbs[s2].st != NBS_FREE;
                int c1 = nb_create_n;
                nbs_scene_reset();
                int back = 0; for (s2 = 0; s2 < NB_MAX; s2++) back += g_nbs[s2].st == NBS_BACK;
                nb_world_step();
                int ok2 = 1; for (s2 = 0; s2 < NB_MAX; s2++) if (g_nbs[s2].st == NBS_STAND) ok2 &= g_nbs[s2].cx == sx[s2] && g_nbs[s2].cy == sy[s2];
                printf("  neue Hub-Szene: %d standen (%d andere), %d wieder hingestellt\n", standing, others, back);
                CHK(g, standing >= 1 && back == standing && nb_create_n == c1 + back && ok2);
                /* Ansprechen: naechster stehender vor dem Spieler, Kampfdaten in g_nb */
                NbSlot *t0 = NULL; for (s2 = 0; s2 < NB_MAX && !t0; s2++) if (g_nbs[s2].st == NBS_STAND) t0 = &g_nbs[s2];
                if (t0) {
                    float a = atan2f(t0->cy - g_fl.y, t0->cx - g_fl.x);
                    g_fl.x = t0->cx - cosf(a) * 150.0f; g_fl.y = t0->cy - sinf(a) * 150.0f; g_fl.yaw = a * 180.0f / FL_PI;
                    g_nb.prev_a = 0; pad_btn = 0x1000; int r = nb_step(); pad_btn = 0;
                    CHK(g, r == 1 && g_nb.state == NB_ASK && g_nb.slot == (int)(t0 - g_nbs) && g_nb.pick == t0->pick &&
                           g_nb.name == t0->name && g_nb.rank == t0->rank && g_nb.kp == t0->kp && !strcmp(g_nb.code, t0->code) &&
                           g_nb.eat == t0->eat && !g_nb.eat_done); /* v68 */
                    int st1 = t0->stay; nb_world_step(); CHK(g, t0->stay == st1); /* im Gespraech: Uhr steht */
                    nh_dialog_free(g_nb.dlg); g_nb.dlg = NULL; nh_msg_scope(0); g_nb.state = NB_IDLE;
                } else CHK(g, t0 != NULL);
                res_unload_n = 0; nbs_reset_all("Test");
                CHK(g, res_unload_n >= 2 * standing);
                for (s2 = 0; s2 < NB_MAX; s2++) CHK(g, g_nbs[s2].st == NBS_FREE && !g_nbs[s2].npath);
            }
            g_nb_max = 0; g_nb_force = pool_index("2kks");
            printf("  bis zu %d Herausforderer: %d\n", NB_MAX, g); ok &= g;
        }
        {   /* v64: Kampf-Anzeige wie Online - Name (Steam / Gamer-Tag) + KP + Rang */
            int g = 1;
            printf("--- 12. v64 Kampf-Anzeige Name/Rang/KP\n");
            CHK(g, nb_rank_of_kp(0) == 1 && nb_rank_of_kp(99) == 1 && nb_rank_of_kp(100) == 2 && nb_rank_of_kp(1300) == 6 &&
                   nb_rank_of_kp(69999) == 39 && nb_rank_of_kp(70000) == 40 && nb_rank_of_kp(500000) == 40);
            for (int r = 1; r <= NB_RANK_N; r++) { int k = nb_kp_in_rank(r); CHK(g, nb_rank_of_kp(k) == r); }
            memset(&g_bh, 0, sizeof g_bh); bh_calls[0] = 0; bh_x = -1; bh_unload = 0;
            put_jmp(mem + 0x1273620, (void *)f_ti_ctor); put_jmp(mem + RVA_COLL_LIST, (void *)f_ti_list);
            put_jmp(mem + RVA_TITLE_IS_A, (void *)f_ti_isA); put_jmp(mem + RVA_TITLE_IS_B, (void *)f_ti_isB);
            put_jmp(mem + 0x1273770, (void *)f_ti_ctx); put_jmp(mem + 0x1273960, (void *)f_ti_noop_i);
            put_jmp(mem + 0x12732b0, (void *)f_ti_free); put_jmp(mem + 0x1273900, (void *)f_ti_noop);
            put_jmp(mem + RVA_TITLE_COMPOSE, (void *)f_ti_compose);
            put_jmp(mem + RVA_COLL_INDEX, (void *)f_bd_index); put_jmp(mem + RVA_BADGE_GRADE, (void *)f_bd_grade);
            put_jmp(mem + RVA_BADGE_GRADE2, (void *)f_bd_grade2); put_jmp(mem + RVA_BADGE_CRY, (void *)f_bd_cry);
            put_jmp(mem + RVA_MSG_TEXT, (void *)f_bd_text);
            *(void **)(mem + RVA_COLLECTION) = fake_cmgr;
            *(uint16_t *)(mem + RVA_CARD_BADGE) = 0x1005; /* Abzeichen-Kennung 5 (+ Kennzeichen-Bit wie 0x847794) */
            *(int16_t *)(mem + RVA_CARD_NAME1) = 12; *(int16_t *)(mem + RVA_CARD_NAME2) = 552;
            g_kp = 1300; g_nb.name = 5; g_nb.rank = 23; g_nb.kp = 17777; mm_ready = 1;
            nh_gauge_update(0, 0, 0, 0); CHK(g, g_bh.state == 0 && !g_bh.ui);            /* aus: nichts */
            g_bh.on = 1;
            nh_gauge_update(0, 0, 0, 0); CHK(g, g_bh.state == 1 && g_bh.ui);
            nh_gauge_update(0, 0, 0, 0); CHK(g, g_bh.state == 1);                        /* Film-Knoten ab Bild 2 */
            nh_gauge_update(0, 0, 0, 0); CHK(g, g_bh.state == 2);
            char want[2048];
            int ra, rb; nh_title_random(5, &ra, &rb);
            CHK(g, g_tA_n == 2 && g_tB_n == 2 && ti_freed >= 1 && (ra == 0 || ra == 3) && (rb == 1 || rb == 4));
            int ra2, rb2; nh_title_random(5, &ra2, &rb2); CHK(g, ra2 == ra && rb2 == rb);  /* fest je Name */
#define TI_CALLS(a, b) "" /* v77c: kein Titel-Text mehr */
            char t2[400]; snprintf(t2, sizeof t2, TI_CALLS("%d", "%d"), ra, rb);
            nh_badge_scan(); CHK(g, g_bdg_n == 3);
            {   uint32_t x = 5u * 2246822519u + 0x165667b1u; x ^= x >> 13; x *= 0x5bd1e995u; x ^= x >> 15;
                int bi = g_bdg[x % 3u], gr = 1 + (int)((x >> 8) % 2u);
                char b2[200]; snprintf(b2, sizeof b2, "nh_badge|CreateDesign('%s',21,'colbadge_icon003',114,125,%d,'',0,0);",
                                       bi == 1 ? "Beinaheunfall" : "Abzeichen", gr);
                strcat(t2, b2); }
            snprintf(want, sizeof want, "all_net1p|Initialize('Spieler  1300 KP',0);nh_rank|setRank(6);txt_id|GetTextFieldWidth();"
                     TI_CALLS("1012", "1552")
                     "nh_badge|CreateDesign('Beinaheunfall',21,'colbadge_icon003',114,125,2,'',0,0);"
                     "all_net2p|Initialize('17777 KP  %s',0);nh_rank|setRank(23);txt_id|GetTextFieldWidth();%s"
                     "all_nut|SetVisible(false);all_nut|gotoAndPlay('out');",
                     nh_names[5], t2);
            printf("  Aufrufe: %s\n  Rang-Symbol 1P bei x %.0f\n", bh_calls, bh_x);
            CHK(g, !strcmp(bh_calls, want) && fabs(bh_x - BH_RANK_X1) < 0.01); /* v68 unter der dunklen Leiste */
            CHK(g, !strcmp(g_bh.title[0], "Titel 1012+1552 mit langem Text") && ti_compose_n == 2); /* v77: Index statt Kennung */
            CHK(g, bh_y_n == 2);                                                          /* v67: Rang beider Seiten hoeher */
            bh_names_off = 0; nh_gauge_update(fake_sm, 0, 0, 0); CHK(g, bh_names_off == 2); /* v67: Figurennamen aus */
            bh_calls[0] = 0; nh_duel_hud_show(0, 0, 0, 0); nh_gauge_update(0, 0, 0, 0);
            CHK(g, !strcmp(bh_calls, "all_nut|SetVisible(true);all_nut|gotoAndPlay('in');")); /* v66 */
            bh_calls[0] = 0; nh_gauge_update(0, 0, 0, 0); CHK(g, !bh_calls[0]);
            nh_duel_hud_hide(0, 0, 0, 0); nh_gauge_update(0, 0, 0, 0); CHK(g, !strcmp(bh_calls, "all_nut|SetVisible(false);all_nut|gotoAndPlay('out');"));
            bh_free(); CHK(g, bh_unload == 1 && !g_bh.ui && !g_bh.on);
            nh_duel_hud_show(0, 0, 0, 0); CHK(g, g_bh.want == 0);                         /* aus: nichts */
            /* v65: Duell-Ryo: Punkte 16+8+30 = 54 -> Rang B (1200), Ryo 1200 * (64+32+30) / 100 */
            dr_calc(80, 40, 30, 0); CHK(g, g_dr.score == 54 && g_dr.rank == 2 && g_dr.ryo == 1512);
            dr_calc(500, 0, 0, 0); CHK(g, g_dr.rank == 0 && g_dr.ryo == 1600 * 400 / 100);
            dr_calc(0, 0, 0, 1); CHK(g, g_dr.rank == 4 && g_dr.ryo == 0);
            {   int r0 = g_ryo, w0 = g_nb_wins, f0 = g_nb_fights, inv0 = 0, inv1 = 0;
                for (int i = 0; i < NH_ITEM_COUNT; i++) inv0 += g_inv[i];
                dr_calc(80, 40, 30, 0); g_dr.valid = 1; dr_reward(1);
                for (int i = 0; i < NH_ITEM_COUNT; i++) inv1 += g_inv[i];
                CHK(g, g_ryo == r0 + 1512 && g_nb_wins == w0 + 1 && g_nb_fights == f0 + 1 && inv1 == inv0); /* v68: keine Zufalls-Items am Ende */
                dr_reward(0); CHK(g, g_ryo == r0 + 1512 && g_nb_fights == f0 + 2 && g_nb_wins == w0 + 1);
                printf("  Duell-Ryo: Rang %c, %d Ryo, Kaempfe %d / Siege %d\n", DR_RANK_CH[g_dr.rank], g_dr.ryo, g_nb_fights, g_nb_wins);
            }
            printf("  Kampf-Anzeige: %d\n", g); ok &= g;
        }
        pad_btn = 0x20; DEMO_UPD(); pad_btn = 0;                                    /* Back: ins Hauptmenue */
        for (i = 0; i < 32; i++) DEMO_UPD();
        onenter(2, SCENE_DEMO, 0);
        CHK(f, back_id == 7 && g_nh_stage == NH_OFF && g_area == AREA_KONOHA && !g_area_door && bgm_stop_n == stop0 + 1);
        printf("  Laden: %d\n", f); ok &= f;
    }
    {   /* v54: Kampf endet ohne 0x3 (z. B. Szenenstapel bis ins Hauptmenue) -> Hauptmenue baut sich auf -> aufgeraeumt */
        int g = 1, rm1 = removed_count;
        static uint8_t fake_surv3[0x1b8];
        uint8_t **survp = (uint8_t **)(g_base + RVA_SURVIVAL_MGR_PTR);
        g_nh_stage = NH_BATTLE; g_nb.pending = 3; g_nb.fought = 1; g_nb.resume = 1;
        g_nb.surv = fake_surv3; *survp = NULL;
        CHK(g, nh_prop_create() && g_nh_param[1]);
        flash(1, 2);
        CHK(g, g_nh_stage == NH_OFF && !g_nh_param[0] && !g_nh_param[1] && removed_count == rm1 + 2);
        CHK(g, *survp == fake_surv3 && !g_nb.surv);
        CHK(g, !g_nb.pending && !g_nb.fought && !g_nb.resume && !g_bh.on);
        printf("  Kampf-Abbruch aufgeraeumt: %d\n", g); ok &= g;
    }

    {   /* v68: Menue-Tasten sammeln (30-Bilder-Flash, 60-Bilder-Spiel) */
        int g = 1;
        printf("--- 13. v79 Menue-Tasten (je Druck genau einmal)\n");
        static uint32_t pad_now[2]; static void *pad_vt[8]; static void *pad_obj; static uint8_t ui_mgr[0x200];
        pad_vt[5] = (void *)f_pad_press; pad_vt[7] = (void *)f_pad_repeat; pad_obj = pad_vt; f_pad_now = pad_now;
        *(void **)(ui_mgr + 0x1a8) = &pad_obj;
        *(void **)(mem + RVA_UI_ROOT_MGR) = ui_mgr;
        put_jmp(mem + RVA_PAD_PRESS_FN, (void *)f_pad_fn_press); put_jmp(mem + RVA_PAD_REPEAT_FN, (void *)f_pad_fn_repeat);
        *(void **)(mem + RVA_PAD_PRESS_TAB) = mem + RVA_PAD_PRESS_FN; *(void **)(mem + RVA_PAD_REPEAT_TAB) = mem + RVA_PAD_REPEAT_FN;
        memset(&g_pl, 0, sizeof g_pl);
        uint8_t r[0x28];
        typedef void (*PadFn)(void *, uint8_t *);
        pl_frame(1); CHK(g, g_pl.hooked == 1 && *(void **)(mem + RVA_PAD_PRESS_TAB) == (void *)pl_press);
        /* v79: Spielschleife 60 B/s, Flash fragt jedes 2. Bild (Druck + Wiederholung, je 2 Aufrufe), Reihenfolge
           Haken/Flash beide Arten und wechselnd; jeder Druck/Impuls muss genau einmal ankommen */
        for (int order = 0; order < 3; order++) {
            unsigned seed = 12345u + (unsigned)order, sent[2] = {0, 0}, got[2] = {0, 0}, same = 1;
            for (int f = 0; f < 4000; f++) {
                seed = seed * 1103515245u + 12345u;
                pad_now[0] = ((seed >> 16) % 7 == 0) ? (1u << ((seed >> 8) % 4)) : 0; /* einzelne Druecke */
                pad_now[1] = ((seed >> 20) % 5 == 0) ? 0x100u : 0;                     /* Wiederholungs-Impulse */
                sent[0] += pad_now[0] ? 1 : 0; sent[1] += pad_now[1] ? 1 : 0;
                int flash_first = order == 2 ? (f / 7) % 2 : order;
                int flash_now = f % 2 == 0;
                if (!flash_first) pl_frame(1);
                if (flash_now) {
                    for (int k = 0; k < 2; k++) {
                        uint8_t r2[0x28];
                        memset(r, 0, sizeof r); ((PadFn)*(void **)(mem + (k ? RVA_PAD_REPEAT_TAB : RVA_PAD_PRESS_TAB)))(NULL, r);
                        memset(r2, 0, sizeof r2); ((PadFn)*(void **)(mem + (k ? RVA_PAD_REPEAT_TAB : RVA_PAD_PRESS_TAB)))(NULL, r2);
                        same &= *(uint32_t *)(r + 0x20) == *(uint32_t *)(r2 + 0x20);
                        uint32_t v = *(uint32_t *)(r + 0x20);
                        while (v) { got[k] += v & 1; v >>= 1; }
                    }
                }
                if (flash_first) pl_frame(1);
            }
            /* Rest abholen */
            pad_now[0] = pad_now[1] = 0; pl_frame(1);
            for (int k = 0; k < 2; k++) {
                memset(r, 0, sizeof r); ((PadFn)*(void **)(mem + (k ? RVA_PAD_REPEAT_TAB : RVA_PAD_PRESS_TAB)))(NULL, r);
                uint32_t v = *(uint32_t *)(r + 0x20); while (v) { got[k] += v & 1; v >>= 1; }
            }
            pl_frame(1);
            /* gleiche Bits in aufeinanderfolgenden Abholungen werden zusammengefasst -> got <= sent, Verlust nur so */
            printf("  Reihenfolge %d: Druecke %u -> %u, Impulse %u -> %u, gleiche Antwort je Runde %d\n", order, sent[0], got[0], sent[1], got[1], same);
            CHK(g, same && got[0] <= sent[0] && got[1] <= sent[1]);
            CHK(g, got[0] * 100 >= sent[0] * 90 && got[1] * 100 >= sent[1] * 80); /* nur gleiche Taste kurz hintereinander verschmilzt */
        }
        /* Einzeldruck: Haken zuerst bzw. Flash zuerst - genau einmal, nie doppelt */
        for (int order = 0; order < 2; order++) {
            unsigned n = 0;
            pad_now[0] = 0x1000;
            if (order) { memset(r, 0, sizeof r); ((PadFn)*(void **)(mem + RVA_PAD_PRESS_TAB))(NULL, r); n += *(uint32_t *)(r + 0x20) == 0x1000; pl_frame(1); }
            else { pl_frame(1); memset(r, 0, sizeof r); ((PadFn)*(void **)(mem + RVA_PAD_PRESS_TAB))(NULL, r); n += *(uint32_t *)(r + 0x20) == 0x1000; }
            pad_now[0] = 0;
            for (int f = 0; f < 6; f++) {
                pl_frame(1);
                if (f % 2) { memset(r, 0, sizeof r); ((PadFn)*(void **)(mem + RVA_PAD_PRESS_TAB))(NULL, r); n += *(uint32_t *)(r + 0x20) == 0x1000; }
            }
            CHK(g, n == 1);
        }
        /* Druck in einem Bild ohne Flash-Abfrage: kommt bei der naechsten an */
        pad_now[0] = 0x2000; pl_frame(1); pad_now[0] = 0; pl_frame(1);
        memset(r, 0, sizeof r); ((PadFn)*(void **)(mem + RVA_PAD_PRESS_TAB))(NULL, r);
        CHK(g, *(uint32_t *)(r + 0x20) == 0x2000);
        pl_frame(1);
        memset(r, 0, sizeof r); ((PadFn)*(void **)(mem + RVA_PAD_PRESS_TAB))(NULL, r);
        CHK(g, *(uint32_t *)(r + 0x20) == 0);
        pad_now[1] = 0x4; pl_frame(0); pad_now[1] = 0;
        memset(r, 0, sizeof r); ((PadFn)*(void **)(mem + RVA_PAD_REPEAT_TAB))(NULL, r);
        CHK(g, *(uint32_t *)(r + 0x20) == 0);      /* Menue zu: nur nativ */
        printf("  Menue-Tasten: %d\n", g); ok &= g;
    }
    {   /* v68: Gegner hat Items gegessen - Wuerfeln, Zustaende im Kampf */
        int g = 1, cnt[3] = {0}, kinds = 0;
        printf("--- 14. v68 Gegner-Effekte\n");
        for (int i = 0; i < 3000; i++) {
            int m = nb_eat_roll(), n = 0;
            for (int k = 0; k < NB_EAT_N; k++) n += (m >> k) & 1;
            CHK(g, n <= 2 && !(m >> NB_EAT_N)); if (n <= 2) cnt[n]++;
            kinds |= m;
        }
        printf("  0/1/2 Items: %d/%d/%d, Arten %x\n", cnt[0], cnt[1], cnt[2], kinds);
        CHK(g, cnt[0] > 700 && cnt[1] > 700 && cnt[2] > 700 && kinds == (1 << NB_EAT_N) - 1);
        put_jmp(mem + RVA_BTL_PLAYER, (void *)f_btl_player); put_jmp(mem + RVA_COND_ADD, (void *)f_cond_add);
        *(void **)(f_eat_pl[0] + 0x11758) = f_eat_pl[0]; *(void **)(f_eat_pl[1] + 0x11758) = f_eat_pl[1];
        int sv_eat = g_nb.eat;
        g_nb.eat = 2 | 8; g_nb.eat_done = 0; f_eat_players = 0; f_eat_log[0] = 0;
        nb_eat_apply(); CHK(g, !g_nb.eat_done && !f_eat_log[0]);      /* Figuren noch nicht da */
        f_eat_players = 2; nb_eat_apply();
        printf("  Zustaende: %s\n", f_eat_log);
        CHK(g, g_nb.eat_done && !strcmp(f_eat_log, "0:12c,-1,20;0:12e,-1,20;1:12c,-1,20;1:12e,-1,20;"));
        f_eat_log[0] = 0; nb_eat_apply(); CHK(g, !f_eat_log[0]);      /* nur einmal je Kampf */
        g_nb.eat = 0; g_nb.eat_done = 0; nb_eat_apply(); CHK(g, !f_eat_log[0]); /* nichts gegessen */
        g_nb.eat = sv_eat; g_nb.eat_done = 0;
        printf("  Gegner-Effekte: %d\n", g); ok &= g;
    }
    {   /* v68: Beute im Kampf wie Storm 4 */
        int g = 1;
        printf("--- 15. v68 Beute im Kampf\n");
        static uint8_t set[0x18 + 2 * 0x90], gm[0x100], ballm[0x40], uim[0x200], di[0x80];
        static int info_dummy;
        uint8_t *sv_set = *(uint8_t **)(mem + RVA_BTL_ITEM_SET);
        f_loot_set = set; f_loot_info = &info_dummy;
        f_loot_vt[0xcc8 / 8] = (void *)f_loot_life; f_loot_vt[0xcd0 / 8] = (void *)f_loot_max;
        f_loot_pl[0][0] = f_loot_vt; f_loot_pl[1][0] = f_loot_vt;
        *(uint8_t **)(mem + RVA_BTL_ITEM_SET) = set;
        *(uint8_t **)(mem + 0x21d7490) = gm; *(void **)(gm + 0xd8) = gm;
        *(uint8_t **)(mem + RVA_BALL_MGR) = ballm; *(uint8_t **)(mem + RVA_UI_FLASH_MGR) = uim;
        put_jmp(mem + RVA_LOOT_PLAYER, (void *)f_loot_player); put_jmp(mem + RVA_LOOT_BALL, (void *)f_loot_ball_fn);
        put_jmp(mem + RVA_LOOT_UI_REQ, (void *)f_loot_req_fn); put_jmp(mem + RVA_ITEM_LOOKUP, (void *)f_loot_lookup);
        int inv0 = 0, inv1 = 0;
        for (int i = 0; i < NH_ITEM_COUNT; i++) inv0 += g_inv[i];
        memset(&g_loot, 0, sizeof g_loot);
        f_loot_l[0] = f_loot_l[1] = 1.0f;
        for (int k = 0; k < 5; k++) loot_step();
        CHK(g, g_loot.on && g_loot.left == LOOT_STEPS && !f_loot_req);          /* volles Leben: nichts */
        for (int st = 9; st >= 0; st--) {                                        /* Gegner verliert je 10 % */
            f_loot_l[1] = st / 10.0f + 0.05f; f_loot_l[1] -= 0.1f; if (f_loot_l[1] < 0) f_loot_l[1] = 0;
            loot_step();
        }
        for (int i = 0; i < NH_ITEM_COUNT; i++) inv1 += g_inv[i];
        printf("  Stufen %d uebrig, %d Beuten (Kugeln %d, Anzeigen %d), Besitz +%d\n", g_loot.left, g_loot.given,
               f_loot_ball, f_loot_req, inv1 - inv0);
        CHK(g, g_loot.left <= 1 && g_loot.given >= 3 && g_loot.given <= LOOT_STEPS && f_loot_ball == g_loot.given &&
               f_loot_req == g_loot.given && inv1 - inv0 == g_loot.given && g_loot.nq == (g_loot.given < 8 ? g_loot.given : 8));
        CHK(g, f_loot_crc == nh_key_crc(NH_ITEMS[g_loot.got[g_loot.ngot - 1]].id));
        int stufe = g_loot.tq[0];
        /* Kugel angekommen: nativer RequestPlayEff (Rueckkehr 0x7757d1) -> Seltenheits-Effekt, Original laeuft weiter */
        dt_calls[0] = 0; dt_vis = -1;
        *(uint8_t **)(di + 0x30) = np_head; /* v85b: Film-Verzeichnis (jeder Pfad -> np_film) */
        {   /* v85b: Einblendung fehlt -> kein Effekt-Zugriff (vorher Absturz exe+72c906) */
            static uint8_t sv[sizeof g_loot]; memcpy(sv, &g_loot, sizeof g_loot);
            int nq0 = g_loot.nq; cut_gone = 1; dt_calls[0] = 0; dt_set_n = 0;
            nh_ui_invoke(di, DT_TEST_PATH, "_root.all_nut", mem + RVA_LOOT_RET_EFF);
            CHK(g, !dt_calls[0] && dt_set_n == 0 && g_loot.nq == (nq0 > 0 ? nq0 - 1 : 0));
            printf("  v85b Einblendung fehlt: Effekt uebersprungen, kein Zugriff\n");
            cut_gone = 0; memcpy(&g_loot, sv, sizeof g_loot);
        }
        int r1 = nh_ui_invoke(di, DT_TEST_PATH, "_root.all_nut", mem + RVA_LOOT_RET_EFF);
        char want[160] = ""; if (stufe >= 0) snprintf(want, sizeof want, "mc_eff|gotoAndPlay('eff_mtr%d');", stufe + 1);
        printf("  Effekt: %s\n", dt_calls);
        CHK(g, r1 == 0 && !strcmp(dt_calls, want) && dt_vis == (stufe >= 0 ? 1 : -1) && g_loot.nq == (g_loot.given < 8 ? g_loot.given : 8) - 1);
        g_loot.nq = 0; dt_calls[0] = 0;
        CHK(g, nh_ui_invoke(di, DT_TEST_PATH, "_root.all_nut", mem + RVA_LOOT_RET_EFF) == 0 && !dt_calls[0]); /* leer: nichts */
        (void)ballm;
        /* v70: "... erhalten!" - neue Einblendung gestartet -> all_nut.m_str */
        {   static uint8_t dst[0x20];
            *(uint8_t **)(uim + 0x1a8) = di; *(uint8_t **)(di + 0x50) = dst; *(int *)(dst + 0x10) = 1;
            int first = g_loot.nm[0], nn0 = g_loot.nn;
            cut_gone = 1; loot_m_str[0] = 0; loot_text(); cut_gone = 0;
            CHK(g, !loot_m_str[0] && g_loot.nn == nn0);                             /* v85b: fehlt -> spaeter */
            loot_m_str[0] = 0; loot_text();
            (void)first;
            printf("  Text: %s\n", loot_m_str);
            CHK(g, !strcmp(loot_m_str, "Erhalten!") && g_loot.nn == nn0 - 1); /* v85: nur "Erhalten!", Bild daneben */
            /* v89: Text (mc_item_txt) wird nie per Skript angefasst; nur Bild + Effekt rechts neben dem Text (Ruhelage 170) */
            loot_x_txt = -777; loot_a_txt = -777;
            loot_cf = 1; loot_tw = 140.0; loot_tw_n = 0; loot_layout();
            CHK(g, loot_tw_n == 1 && loot_x_icon == LOOT_TX + 140.0 + LOOT_ICON_GAP && loot_x_eff == loot_x_icon);
            CHK(g, LOOT_TX == 170.0 && loot_a_icon == 0.0);                       /* Bild 1: Alpha 0 wie in der Datei */
            loot_x_icon = -1; loot_layout(); CHK(g, loot_x_icon == -1);           /* gleiche Breite + Bild: nicht nochmal */
            loot_tw = 150.0; loot_layout(); CHK(g, loot_x_icon == LOOT_TX + 150.0 + LOOT_ICON_GAP); /* nachgemessen */
            loot_x_icon = -1; loot_tw = 4.0; loot_layout(); CHK(g, loot_x_icon == -1);  /* v85b: Leer-Text zaehlt nicht */
            cut_gone = 1; loot_tw = 200.0; loot_layout(); CHK(g, loot_x_icon == -1); cut_gone = 0; /* fehlt: nichts setzen */
            loot_tw = 150.0;
            loot_cf = 2; loot_layout(); CHK(g, loot_a_icon == 0.0 && loot_x_icon == LOOT_TX + 150.0 + LOOT_ICON_GAP - 10);
            loot_cf = 4; loot_layout(); CHK(g, loot_a_icon == 0.5);
            loot_cf = 6; loot_layout(); CHK(g, loot_a_icon == 1.0 && loot_x_icon == LOOT_TX + 150.0 + LOOT_ICON_GAP);
            loot_cf = 12; loot_layout(); CHK(g, loot_a_icon == 0.4 && loot_x_eff == LOOT_TX + 150.0 + LOOT_ICON_GAP);
            for (int q = 0; q < 40; q++) loot_layout();
            CHK(g, loot_tw_n == LOOT_LAY_FRAMES && g_loot.lay_frames == 0);       /* nur die ersten Bilder messen */
            loot_cf = 14; loot_layout(); CHK(g, loot_a_icon == 0.0);               /* folgt weiter */
            loot_cf = 99; loot_a_icon = -1; loot_layout(); CHK(g, loot_a_icon == -1); /* ueber Ende = Bild 14, schon gesetzt */
            loot_cf = 6; loot_layout();
            CHK(g, loot_x_txt == -777 && loot_a_txt == -777);                       /* Text nie angefasst */
            printf("  v89 Beute: Text bleibt beim Zeitstrahl (x 170), Bild x %.0f Alpha %.2f\n", loot_x_icon, loot_a_icon);
            CHK(g, loot_y == LOOT_TXT_Y); /* v78: ueber den Werkzeugen */
            loot_m_str[0] = 0; loot_text(); CHK(g, !loot_m_str[0]);                 /* dieselbe: nicht nochmal */
            *(uint8_t **)(uim + 0x1a8) = NULL; loot_text(); *(uint8_t **)(uim + 0x1a8) = di; loot_text();
            CHK(g, loot_m_str[0] && g_loot.nn == nn0 - 2);                           /* naechste (gleiche Adresse) */
            *(uint8_t **)(uim + 0x1a8) = NULL;
        }
        /* Stufen der Werkzeuge nach Preis */
        CHK(g, loot_tier_of(inv_find("BATTLE_ITEM144")) == 0 && loot_tier_of(inv_find("BATTLE_ITEM90")) == 1 &&
               loot_tier_of(inv_find("BATTLE_ITEM84")) == 2 && loot_tier_of(inv_find("BATTLE_ITEM83")) == 3);
        *(uint8_t **)(mem + RVA_BTL_ITEM_SET) = sv_set; *(uint8_t **)(mem + RVA_BALL_MGR) = NULL;
        *(uint8_t **)(mem + RVA_UI_FLASH_MGR) = NULL; *(uint8_t **)(mem + 0x21d7490) = NULL;
        memset(&g_loot, 0, sizeof g_loot);
        printf("  Beute: %d\n", g); ok &= g;
    }
    {   /* v69: Herausforderer-Palette (zufaellig, Anzahl nach Rang) + Werkzeug-Anzahl txt_stock */
        int g = 1;
        printf("--- 16. v69 Werkzeug-Anzahl\n");
        static uint8_t bis[0x18 + 2 * 0x90], pa[0x600], pb[0x600], ui[16];
        uint8_t *sv_p0 = g_nh_param[0], *sv_p1 = g_nh_param[1], *sv_set = *(uint8_t **)(mem + RVA_BTL_ITEM_SET);
        int sv_pal[NG_PAL], sv_inv[NH_ITEM_COUNT], sv_hooked = g_nbi_hooked, sv_rank = g_nb.rank;
        memcpy(sv_pal, g_pal, sizeof g_pal); memcpy(sv_inv, g_inv, sizeof g_inv);
        *(uint8_t **)(mem + RVA_BTL_ITEM_SET) = bis; g_nh_param[0] = pa; g_nh_param[1] = pb; g_nbi_hooked = 1;
        *(uint8_t **)(mem + RVA_PAL_UI) = ui;
        int w76 = inv_find("BATTLE_ITEM76"), w144 = inv_find("BATTLE_ITEM144");
        g_inv[w76] = 2; g_inv[w144] = 5; g_pal[0] = w76; g_pal[1] = -1; g_pal[2] = w144; g_pal[3] = -1;
        /* Spieler-Palette bleibt; Herausforderer: 4 verschiedene, Anzahl nach Rangstufe */
        static const struct { int rank, cnt; } rk[] = {{1, 1}, {16, 1}, {17, 2}, {28, 2}, {29, 3}, {40, 3}};
        for (int r = 0; r < 6; r++) {
            g_nb.rank = rk[r].rank; nbi_setup(pb);
            int32_t *oi = (int32_t *)(pb + NB_ITEM_IDS2), *on = (int32_t *)(pb + NB_ITEM_NUM2);
            int dist = 1;
            for (int a = 0; a < NG_PAL; a++) for (int b = a + 1; b < NG_PAL; b++) dist &= oi[a] != oi[b];
            CHK(g, dist && oi[0] != -1 && on[0] == rk[r].cnt && on[3] == rk[r].cnt && g_nbi.oleft[1] == rk[r].cnt &&
                   g_nbi.oinv[2] >= 0 && oi[2] == (int32_t)nh_key_crc(NH_ITEMS[g_nbi.oinv[2]].id) &&
                   !memcmp(pa + NB_ITEM_IDS2, pb + NB_ITEM_IDS2, 32));
            CHK(g, ((int32_t *)(pb + NB_ITEM_IDS))[0] == (int32_t)nh_key_crc("BATTLE_ITEM76") &&
                   ((int32_t *)(pb + NB_ITEM_NUM))[0] == 2);                     /* eigene Palette unveraendert */
        }
        printf("  Herausforderer: %s %s %s %s x%d\n", NH_ITEMS[g_nbi.oinv[0]].id, NH_ITEMS[g_nbi.oinv[1]].id,
               NH_ITEMS[g_nbi.oinv[2]].id, NH_ITEMS[g_nbi.oinv[3]].id, g_nbi.oleft[0]);
        /* Aufbau der Palette (SetItemNum-Stelle) -> 4 Zahlen der Seite */
        stk_calls[0] = 0;
        CHK(g, nh_ui_invoke(ui, "duel_cmn", "_root.all_nut.all_item_1p.mc_item", mem + RVA_PAL_RET_NUM1) == 0);
        CHK(g, nh_ui_invoke(ui, "duel_cmn", "_root.all_nut.all_item_2p.mc_item", mem + RVA_PAL_RET_NUM2) == 0);
        printf("  Aufbau: %s\n", stk_calls);
        CHK(g, !strcmp(stk_calls, "1p.t=2;1p.l=5;1p.b=;1p.r=;2p.t=3;2p.l=3;2p.b=3;2p.r=3;"));
        /* Benutzen: Spieler oben, Herausforderer rechts (3x -> gesperrt) */
        uint8_t *r0 = bis + 0x18, *r1 = bis + 0x18 + 0x90;
        float full = 100.0f;
        g_stk_dirty = 0; stk_calls[0] = 0;
        memcpy(r0 + 0xc, &full, 4); nh_item_gauge_zero(r0, 0);
        for (int k = 0; k < 3; k++) { memcpy(r1 + 3 * 8 + 0xc, &full, 4); nh_item_gauge_zero(r1, 3); }
        CHK(g, g_nbi.left[0] == 1 && g_nbi.oleft[3] == 0 && g_nbi.oused[3] == 3 && g_stk_dirty);
        CHK(g, nh_item_gauge_full(r1, 3) == 1 && nh_item_gauge_add(r1, 3) == 1 && !nh_item_gauge_full(r1, 2)); /* gesperrt */
        memcpy(r1 + 3 * 8 + 0xc, &full, 4); nh_item_gauge_zero(r1, 3); CHK(g, g_nbi.oleft[3] == 0 && g_nbi.oused[3] == 3);
        stk_step();
        printf("  Nach Benutzen: %s\n", stk_calls);
        CHK(g, !strcmp(stk_calls, "1p.t=1;1p.l=5;1p.b=;1p.r=;2p.t=3;2p.l=3;2p.b=3;2p.r=0;") && !g_stk_dirty);
        stk_calls[0] = 0; stk_step(); CHK(g, !stk_calls[0]);                       /* keine Aenderung: nichts */
        /* Kampfende: Herausforderer-Verbrauch aendert den Besitz nicht; ausserhalb -> leer */
        nbi_finish("Test");
        CHK(g, g_inv[w76] == 1 && g_inv[w144] == 5 && !g_nbi.active);
        stk_calls[0] = 0;
        nh_ui_invoke(ui, "duel_cmn", "_root.all_nut.all_item_1p.mc_item", mem + RVA_PAL_RET_NUM1);
        CHK(g, !strcmp(stk_calls, "1p.t=;1p.l=;1p.b=;1p.r=;"));
        *(uint8_t **)(mem + RVA_BTL_ITEM_SET) = sv_set; *(uint8_t **)(mem + RVA_PAL_UI) = NULL;
        g_nbi_hooked = sv_hooked; g_nh_param[0] = sv_p0; g_nh_param[1] = sv_p1; g_nb.rank = sv_rank;
        memcpy(g_pal, sv_pal, sizeof g_pal); memcpy(g_inv, sv_inv, sizeof g_inv); memset(&g_nbi, 0, sizeof g_nbi);
        printf("  Werkzeug-Anzahl: %d\n", g); ok &= g;
    }

    {   /* v71: Menue "Ninjas" - Karten, Erwachen, Speichern */
        int g = 1;
        printf("--- 17. v71 Ninjas + Erwachen\n");
        int sv_cards[NJ_ALL_N], sv_awake[NJ_ALL_N], sv_pick = g_nb.pick, sv_ryo = g_ryo;
        memcpy(sv_cards, g_nj_cards, sizeof sv_cards); memcpy(sv_awake, g_nj_awake, sizeof sv_awake);
        memset(g_nj_cards, 0, sizeof g_nj_cards); memset(g_nj_awake, 0, sizeof g_nj_awake);
        CHK(g, NJ_ICON_N == NB_POOL_N);
        int kids = nj_count(2), all = nj_count(1), kks = nj_find("2kks"), nrt = nj_find("1nrt");
        printf("  Figuren %d, erwacht %d, nicht erwacht %d, Symbol 2kks '%s'\n", all, kids, nj_count(3), nj_icon[kks]);
        CHK(g, all == NJ_ALL_N && kids == 15 && nj_count(3) == NJ_ALL_N - 15 && kks >= 0 && nrt >= 0); /* v74 alle */
        CHK(g, nj_awake(nrt) && !nj_awake(kks) && !strcmp(nj_icon[kks], "charicon_s/s_kks2.xfbin"));
        CHK(g, nj_awake(nj_nth(1, 0)) && !nj_awake(nj_nth(1, 15)) && nj_nth(1, NJ_ALL_N) == -1); /* erwacht zuerst */
        /* Karte nur bei Sieg mit Rang S/A gegen genau diesen Herausforderer */
        g_nb.pick = kks + 1;
        dr_calc(500, 0, 0, 0); g_dr.valid = 1; dr_reward(1); CHK(g, g_nj_cards[kks] == 1);          /* S */
        dr_calc(80, 40, 30, 0); g_dr.valid = 1; dr_reward(1); CHK(g, g_nj_cards[kks] == 1);         /* B: keine */
        dr_calc(500, 0, 0, 0); g_dr.valid = 1; dr_reward(0); CHK(g, g_nj_cards[kks] == 1);          /* Niederlage */
        g_dr.valid = 0; dr_reward(1); CHK(g, g_nj_cards[kks] == 1);                                 /* keine Werte */
        /* 40 Karten: bereit, steht ganz oben, Reiter "Nicht erwacht" */
        g_nj_cards[kks] = 41;
        CHK(g, nj_ready(kks) && nj_nth(1, 0) == kks && nj_nth(3, 0) == kks && nj_count(2) == 15);
        /* Erwachen: Fenster mit Name, Nein -> nichts; Ja -> erwacht, 1 Karte uebrig, Liste neu */
        static uint8_t fake_ui[64];
        g_it.ui = fake_ui; g_it.kind = 1; g_it.state = 2; g_it.decide = 1; g_it.sel = 0;
        nj_calls[0] = 0;
        nj_scale_n = 0; it_step(); CHK(g, nj_scale_n == 0);                                       /* Fenster offen: Liste steht */
        g_it.decide = 0; it_step(); CHK(g, nj_scale_n == IT_DISP); g_it.decide = 1;              /* Portraets 0.52 */
        it_step(); CHK(g, g_nj_dlg && strstr(g_nj_ask_txt, "Kakashi") && g_msg_scope == NH_MSG_NINJA);
        printf("  Frage: %s\n", g_nj_ask_txt);
        it_step(); CHK(g, g_nj_dlg != NULL);                                                         /* offen */
        *(int32_t *)(g_nj_dlg + 0x1d0) = 1; *(int32_t *)(g_nj_dlg + 0x1d4) = 3; it_step();
        CHK(g, !g_nj_dlg && !g_it.decide && !nj_awake(kks) && g_nj_cards[kks] == 41 && g_msg_scope == 0);
        CHK(g, !strcmp(nj_calls, "UpdataUseItem;SetUpKeyHelp;EnablePad;"));
        g_it.decide = 1; g_it.sel = 0; it_step();
        *(int32_t *)(g_nj_dlg + 0x1d0) = 0; *(int32_t *)(g_nj_dlg + 0x1d4) = 3; it_step();
        CHK(g, nj_awake(kks) && g_nj_awake[kks] && g_nj_cards[kks] == 1 && nj_count(2) == 16 && !g_it.decide);
        /* nicht bereit (z. B. veralteter Index) -> kein Fenster, Liste wieder an */
        nj_calls[0] = 0; g_it.decide = 1; g_it.sel = 3; it_step();
        CHK(g, !g_nj_dlg && !g_it.decide && !strcmp(nj_calls, "UpdataUseItem;SetUpKeyHelp;EnablePad;"));
        /* Speichern + Laden */
        g_nj_cards[nrt] = 7; inv_save();
        memset(g_nj_cards, 0, sizeof g_nj_cards); memset(g_nj_awake, 0, sizeof g_nj_awake);
        g_inv_loaded = 0; inv_load();
        CHK(g, g_nj_cards[kks] == 1 && g_nj_awake[kks] && g_nj_cards[nrt] == 7 && !g_nj_awake[nrt] && nj_awake(nrt));
        memset(&g_it, 0, sizeof g_it);
        memcpy(g_nj_cards, sv_cards, sizeof sv_cards); memcpy(g_nj_awake, sv_awake, sizeof sv_awake);
        g_nb.pick = sv_pick; g_ryo = sv_ryo; inv_save();
        printf("  Ninjas: %d\n", g); ok &= g;
    }

    {   /* v72: Team-Formation - Roster der Erwachten, Rueckkehr nach 0x176, Speichern, Kampf-Team */
        int g = 1;
        printf("--- 18. v72 Team-Formation\n");
        int sv_cards[NB_POOL_N], sv_awake[NB_POOL_N], sv_stage = g_nh_stage, sv_chara = g_hub_chara, sv_cos = g_hub_costume;
        memcpy(sv_cards, g_nj_cards, sizeof sv_cards); memcpy(sv_awake, g_nj_awake, sizeof sv_awake);
        memset(g_nj_awake, 0, sizeof g_nj_awake);
        int kks = nj_find("2kks");
        g_nj_awake[kks] = 1;
        /* Roster: 2nrt (nicht erwacht), 2kks x2 Kostueme, 1nrt x2 (Kind) */
        static uint8_t ent[5][ENTRY_SIZE], fmgr[0x100];
        static const struct { const char *c; int pg, sl, cos; } R[5] = {
            {"2nrt00", 0, 1, 0}, {"2kks00", 0, 3, 0}, {"2kks01", 0, 3, 1}, {"1nrt00", 5, 1, 0}, {"1nrt02", 5, 1, 1}};
        uint8_t *vec[5];
        for (int k = 0; k < 5; k++) {
            memset(ent[k], 0, ENTRY_SIZE); *(const char **)ent[k] = R[k].c;
            *(int *)(ent[k] + 8) = R[k].pg; *(int *)(ent[k] + 0xc) = R[k].sl; *(int *)(ent[k] + 0x10) = R[k].cos; vec[k] = ent[k];
        }
        uint8_t **vb = vec, **ve = vec + 5;
        memset(fmgr, 0, sizeof fmgr); memcpy(fmgr + 0x30, &vb, 8); memcpy(fmgr + 0x38, &ve, 8); memcpy(fmgr + 0x40, &ve, 8);
        uint8_t *sv_mgr = *(uint8_t **)(mem + RVA_SELPARAM_MGR);
        int sv_sw = g_roster_swapped;
        g_roster_swapped = 0;
        *(uint8_t **)(mem + RVA_SELPARAM_MGR) = fmgr;
        *(int32_t *)(fmgr + 0xd8) = 1;                                 /* v79: Zufall aus Liste 2 an */
        CHK(g, tf_install_roster() && *(int32_t *)(fmgr + 0xd8) == 0);  /* waehrend der Auswahl gesperrt */
        uint8_t **nb = *(uint8_t ***)(fmgr + 0x30), **ne = *(uint8_t ***)(fmgr + 0x38);
        CHK(g, ne - nb == 4 && !strcmp(*(const char **)nb[0], "2kks00") && *(int *)(nb[0] + 8) == 0 && *(int *)(nb[0] + 0xc) == 1 &&
               *(int *)(nb[1] + 0xc) == 1 && *(int *)(nb[1] + 0x10) == 1 && !strcmp(*(const char **)nb[2], "1nrt00") &&
               *(int *)(nb[2] + 8) == 0 && *(int *)(nb[3] + 0xc) == 2);
        CHK(g, !tf_install_roster());                                   /* schon getauscht */
        {   /* v72e: Roster-Suche - Treffer, fremder Code ausserhalb/innerhalb der Team-Formation */
            int st = g_nh_stage;
            g_nh_stage = NH_DEMO;
            CHK(g, nh_roster_find(fmgr, "2kks01") == nb[1] && nh_roster_find(fmgr, "2nrt00") == NULL);
            g_nh_stage = NH_TEAM;
            CHK(g, nh_roster_find(fmgr, "2nrt00") == nb[0] && nh_roster_find(fmgr, NULL) == NULL);
            g_nh_stage = st;
        }
        nh_restore_roster();
        CHK(g, *(uint8_t ***)(fmgr + 0x30) == vb && !g_roster_swapped && *(int32_t *)(fmgr + 0xd8) == 1 && g_saved_rand == -1);
        *(uint8_t **)(mem + RVA_SELPARAM_MGR) = sv_mgr; g_roster_swapped = sv_sw;
        /* Rueckkehr: bestaetigt, Anfuehrer Kakashi (kein Kind) + Hilfe Naruto (Kind) + Hilfe 2nrt (nicht erwacht -> leer) */
        static uint8_t bp[PARAM_SIZE], fprm[0x48];
        memset(bp, 0, sizeof bp); memset(fprm, 0, sizeof fprm);
        *(int32_t *)(bp + 0xF0) = nb_pool[kks].id; *(int32_t *)(bp + 0xF4) = 1;
        *(int32_t *)(bp + 0xF0 + 0x70) = 46; *(int32_t *)(bp + 0xF4 + 0x70) = 2;
        *(int32_t *)(bp + 0xF0 + 0xe0) = nb_pool[nj_find("2nrt")].id;
        *(int32_t *)(fprm + 0x1c) = 1;
        uint8_t *sv_p0 = g_nh_param[0], *sv_p1 = g_nh_param[1];
        g_nh_param[0] = NULL; g_nh_param[1] = NULL;
        g_nh_stage = NH_TEAM; g_tf.pushed = 1; g_area_push = 0; g_nb.resume = 0;
        nh_bms_onenter(fake_scene_for_tf, NULL, 0, 0); /* fremder Weg: nichts */
        g_nh_param[0] = bp;
        tf_after(fprm);
        CHK(g, g_team_id[0] == nb_pool[kks].id && g_team_cos[0] == 1 && g_team_id[1] == 46 && g_team_cos[1] == 2 &&
               g_team_id[2] == 0 && g_hub_chara == nb_pool[kks].id && g_hub_costume == 1); /* v74: Erwachsener -> Hub-Figur */
        (void)sv_chara;
        CHK(g, g_nh_stage == NH_DEMO && g_area_push && g_nb.resume && !g_tf.pending && !g_tf.pushed && !g_nh_param[0]);
        /* Anfuehrer Kind (Naruto, Kostuem 2) -> Hub-Figur */
        *(int32_t *)(bp + 0xF0) = 46; *(int32_t *)(bp + 0xF4) = 2;
        g_nh_param[0] = bp; g_nh_stage = NH_TEAM; tf_after(fprm);
        CHK(g, g_team_id[0] == 46 && g_hub_chara == 46);
        printf("  Hub-Szene: %s\n", g_hub_demo);
        /* abgebrochen -> Team bleibt */
        *(int32_t *)(bp + 0xF0) = nb_pool[kks].id; *(int32_t *)(fprm + 0x1c) = 0;
        g_nh_param[0] = bp; g_nh_stage = NH_TEAM; tf_after(fprm);
        CHK(g, g_team_id[0] == 46);
        {   /* v89: gleiche Figur + Kostuem, Auswahl meldet Grundfarbe -> bisherige Farbe bleibt; andere Farbe/Figur gilt */
            *(int32_t *)(fprm + 0x1c) = 1;
            *(int32_t *)(bp + 0xF0) = 46; *(int32_t *)(bp + 0xF4) = 2; *(int32_t *)(bp + 0xF0 + TEAM_COLOR) = 0;
            g_team_raw_ok[0] = 1; memcpy(g_team_raw[0], bp + 0xF0, TEAM_SLOT); *(int32_t *)(g_team_raw[0] + TEAM_COLOR) = 3;
            g_nh_param[0] = bp; g_nh_stage = NH_TEAM; tf_after(fprm);
            CHK(g, g_team_id[0] == 46 && *(int32_t *)(g_team_raw[0] + TEAM_COLOR) == 3);
            *(int32_t *)(bp + 0xF0 + TEAM_COLOR) = 1;
            g_nh_param[0] = bp; g_nh_stage = NH_TEAM; tf_after(fprm);
            CHK(g, *(int32_t *)(g_team_raw[0] + TEAM_COLOR) == 1);     /* neu gewaehlt: gilt */
            *(int32_t *)(bp + 0xF0 + TEAM_COLOR) = 0; *(int32_t *)(bp + 0xF4) = 0;
            g_nh_param[0] = bp; g_nh_stage = NH_TEAM; tf_after(fprm);
            CHK(g, *(int32_t *)(g_team_raw[0] + TEAM_COLOR) == 0);     /* anderes Kostuem: Grundfarbe gilt */
            *(int32_t *)(bp + 0xF4) = 2;
            g_nh_param[0] = bp; g_nh_stage = NH_TEAM; tf_after(fprm);   /* Stand wie vorher (Naruto, Kostuem 2) */
            CHK(g, g_team_id[0] == 46 && g_team_cos[0] == 2);
            printf("  v89 Farbe behalten: ok\n");
        }
        {   /* v79: Kostuem-Feld 0, Wahl-Text "1nrt02" -> Kostuem 2; "1ssk00" bleibt 0; fremder Text aendert nichts */
            static uint8_t side[0x400], ui[0x470], tbl_gm[0x140];
            static const char *codes[3] = {"1nrt02", "1ssk00", "9xxx00"};
            const char **cb = codes, **ce = codes + 3;
            memset(side, 0, sizeof side); memset(ui, 0, sizeof ui);
            memcpy(side + 0x18, &cb, 8); memcpy(side + 0x20, &ce, 8);
            *(int32_t *)(side + 0x3f0) = 0; *(int32_t *)(side + 0x3f4) = 1; *(int32_t *)(side + 0x3f8) = 1;
            *(uint8_t **)(ui + 0x460) = side;
            static uint8_t my_ref[0x20], my_bms[0x150];
            uint8_t *sv_ref = *(uint8_t **)(fake_node + 8), *sv_gm = *(uint8_t **)(mem + 0x21d7490);
            *(uint8_t **)(fake_node + 8) = my_ref; *(uint8_t **)(my_ref + 0x10) = my_bms;
            CHK(g, tf_bms_obj() == my_bms);
            *(uint8_t **)(my_bms + 0x140) = ui;
            *(uint8_t **)(tbl_gm + 0x130) = tbl_gm; *(uint8_t **)(mem + 0x21d7490) = tbl_gm;
            put_jmp(mem + RVA_CODE_RECORD, (void *)f_code_rec);
            int id3[3] = {47, 46, 0}, cos3[3] = {0, 0, 0};
            CHK(g, tf_side_codes(id3, cos3) == 1 && cos3[0] == 0 && cos3[1] == 2 && cos3[2] == 0);
            int id4[3] = {46, 0, 0}, cos4[3] = {1, 0, 0};                 /* Feld gesetzt: Feld gilt */
            CHK(g, tf_side_codes(id4, cos4) == 0 && cos4[0] == 1);
            *(uint8_t **)(fake_node + 8) = sv_ref; *(uint8_t **)(mem + 0x21d7490) = sv_gm;
            printf("  v79 Kostuem aus Wahl-Text: ok\n");
        }
        {   /* v80: Meistgespielt-Datensatz - bekannt, unbekannt (Ersatz erster Listeneintrag), leere Liste (fester Ersatz) */
            static uint8_t tbl[0x220], ent[12];
            *(uint32_t *)(ent + 8) = 5;
            uint8_t *eb = ent, *ee = ent + 12;
            memset(tbl, 0, sizeof tbl); memcpy(tbl + 0x208, &eb, 8); memcpy(tbl + 0x210, &ee, 8);
            put_jmp(mem + RVA_CHARA_REC, (void *)f_chara_rec);
            CHK(g, nh_card_rec(tbl, 5) == f_rec5 && nh_card_rec(tbl, 0x10009) == f_rec5);
            memcpy(tbl + 0x210, &eb, 8);
            uint8_t *fb = nh_card_rec(tbl, 77);
            CHK(g, fb == g_card_rec_fb && *(int32_t *)(fb + 4) == 46 && *(int32_t *)(fb + 8) == 0);
            printf("  v80 Meistgespielt abgesichert: ok\n");
        }
        {   /* v80: Anpassungen im Ninja Battle - Nummer aus Platz+0x28 nur im Kampf, Seite 0, gueltiger Platz */
            static uint8_t kobj[0x131d10 + 0x20];
            int32_t *arr = (int32_t *)(kobj + 0x131d10);
            int sid[3], sok[3], spend = g_nb.pending;
            uint8_t sraw[3][TEAM_SLOT];
            memcpy(sid, g_team_id, sizeof sid); memcpy(sok, g_team_raw_ok, sizeof sok); memcpy(sraw, g_team_raw, sizeof sraw);
            for (int q = 0; q < 6; q++) arr[q] = -1;
            g_team_id[0] = 46; g_team_raw_ok[0] = 1; memset(g_team_raw[0], 0, TEAM_SLOT);
            *(int32_t *)g_team_raw[0] = 46; *(int32_t *)(g_team_raw[0] + 0x28) = -1; *(int32_t *)(g_team_raw[0] + TEAM_CUST) = 2;
            g_team_id[1] = 25; g_team_raw_ok[1] = 1; memset(g_team_raw[1], 0, TEAM_SLOT);
            *(int32_t *)g_team_raw[1] = 25; *(int32_t *)(g_team_raw[1] + TEAM_CUST) = -1;
            g_nb.pending = 0; nh_acc_attach(kobj, 0, 0, NULL);
            CHK(g, arr[0] == -1);                       /* ausserhalb des Ninja Battle: nichts */
            g_nb.pending = 3;
            nh_acc_attach(kobj, 1, 0, NULL); CHK(g, arr[3] == -1 && arr[0] == -1); /* Gegnerseite: nichts */
            nh_acc_attach(kobj, 0, 0, NULL); CHK(g, arr[0] == 2);
            nh_acc_attach(kobj, 0, 1, NULL); CHK(g, arr[1] == -1); /* keine Anpassung gewaehlt */
            nh_acc_attach(kobj, 0, 5, NULL); CHK(g, arr[2] == -1); /* ungueltiges Mitglied */
            *(int32_t *)g_team_raw[0] = 47; arr[0] = -1;
            nh_acc_attach(kobj, 0, 0, NULL); CHK(g, arr[0] == -1); /* Platz passt nicht zur Figur */
            memcpy(g_team_id, sid, sizeof sid); memcpy(g_team_raw_ok, sok, sizeof sok); memcpy(g_team_raw, sraw, sizeof sraw);
            g_nb.pending = spend;
            printf("  v80 Anpassungen im Kampf: ok\n");
        }
        {   /* v81: Hub-Figur bekommt Farbe (Datei laden, dann 0x5f5890) und Zubehoer der Anpassung (0x11e960) */
            int sid[3], sok[3], scos[3], shc = g_hub_chara, shk = g_hub_costume; char shcode[8];
            uint8_t sraw[3][TEAM_SLOT], *sv_gm = *(uint8_t **)(mem + 0x21d7490);
            static uint8_t gm[0x140], im[0x40], it[2][0x50], mgr[0x40], pmgr[8], okm[8];
            static uint8_t th_o[0x30], tn_o[0x50], th_i[0x30], tn_i[0x50], acc_a[0xf0], acc_b[0xf0]; static uint8_t *acc_arr[11];
            /* v86: Verwalter-Baum Seite 0 -> Figur 25 -> 11 Plaetze */
            th_o[0x19] = 1; *(uint8_t **)(th_o + 8) = tn_o; *(uint8_t **)tn_o = th_o; *(uint8_t **)(tn_o + 0x10) = th_o;
            *(int32_t *)(tn_o + 0x20) = 0; *(uint8_t **)(tn_o + 0x40) = th_i;
            th_i[0x19] = 1; *(uint8_t **)(th_i + 8) = tn_i; *(uint8_t **)tn_i = th_i; *(uint8_t **)(tn_i + 0x10) = th_i;
            *(int32_t *)(tn_i + 0x20) = 25; *(uint8_t ***)(tn_i + 0x40) = acc_arr;
            *(uint8_t **)(mgr + 0x38) = th_o; memset(acc_arr, 0, sizeof acc_arr);
            static uint8_t *items[2]; static const char n0[] = "acc_hat01", n1[] = "acc_mask02";
            memcpy(sid, g_team_id, sizeof sid); memcpy(sok, g_team_raw_ok, sizeof sok); memcpy(scos, g_team_cos, sizeof scos);
            memcpy(sraw, g_team_raw, sizeof sraw); memcpy(shcode, g_hub_code, 8);
            put_jmp(mem + RVA_CAST_FIND, (void *)f_hx_castfind); put_jmp(mem + RVA_PL_SET_COLOR, (void *)f_hx_color);
            put_jmp(mem + RVA_FILE_EXISTS, (void *)f_hx_exists); put_jmp(mem + RVA_CUST_INDEX, (void *)f_hx_index);
            put_jmp(mem + RVA_ACC_ATTACH_PRM, (void *)f_hx_prm); put_jmp(mem + RVA_XF_HANDLE, (void *)f_hx_handle);
            put_jmp(mem + RVA_ACC_CREATE, (void *)f_hx_create); put_jmp(mem + RVA_ACC_REFRESH, (void *)f_hx_refresh);
            put_jmp(mem + RVA_ACC_CLEAR, (void *)f_hx_clear);
            *(uint8_t **)(gm + 0x130) = gm; *(uint8_t **)(mem + 0x21d7490) = gm;
            int32_t *set = (int32_t *)(mem + 0x225e1f8 + 3 * 0x78 + 8 + 1 * 0x1c);
            for (int q = 0; q < 7; q++) set[q] = -1;
            set[2] = 700; set[4] = 701;                          /* Platz 0 und 2 belegt */
            *(int32_t *)(it[0] + 0x38) = 0xb; *(int32_t *)(it[0] + 0x34) = 700; *(const char **)(it[0] + 0x48) = n0;
            *(int32_t *)(it[1] + 0x38) = 0xb; *(int32_t *)(it[1] + 0x34) = 701; *(const char **)(it[1] + 0x48) = n1;
            items[0] = it[0]; items[1] = it[1];
            uint8_t **ib = items, **ie = items + 2;
            memcpy(im + 0x30, &ib, 8); memcpy(im + 0x38, &ie, 8);
            *(uint8_t **)(mem + 0x21d75c0) = im; *(uint8_t **)(mem + 0x21d75f0) = mgr;
            *(uint8_t **)(mem + 0x21d75e8) = okm; *(uint8_t **)(mem + 0x21d75e0) = pmgr;
            memset(hx_castbuf, 0, sizeof hx_castbuf);
            *(uint8_t **)(hx_castbuf + 0x70) = hx_player; *(uint8_t **)(hx_player + 0x208) = hx_pm;
            *(uint8_t **)(hx_pm + 0x20) = hx_mdlobj;
            *(int32_t *)(hx_pm + 0x32e0) = -1; *(int32_t *)(hx_pm + 0x18) = 0; /* v83: neues Modell (0x5f27f2); v84: Figur 0 wie ByChunk */
            put_jmp(mem + RVA_MODEL_NAME, (void *)f_hx_mname); *(int32_t *)(hx_player + 0xcc8) = 25; *(int32_t *)(hx_player + 0xccc) = 5;
            snprintf(g_hub_code, 8, "2itc"); g_hub_chara = 25; g_hub_costume = 5;
            g_team_id[0] = 25; g_team_cos[0] = 5; g_team_raw_ok[0] = 1; memset(g_team_raw[0], 0, TEAM_SLOT);
            *(int32_t *)g_team_raw[0] = 25; *(int32_t *)(g_team_raw[0] + TEAM_COLOR) = 2; *(int32_t *)(g_team_raw[0] + TEAM_CUST) = 1;
            memset(&g_hx, 0, sizeof g_hx); res_loads[0] = res_unloads[0] = 0; hx_create_names[0] = 0;
            int ul0 = res_unload_n, fl_leave = g_fl.leaving; g_fl.leaving = 0;
            res_ready = 0;
            hx_scene(); hx_step();
            CHK(g, !strcmp(res_loads, "data/spc/8itbbod1_col3.xfbin;data/accessory/acc_hat01.xfbin;data/accessory/acc_mask02.xfbin;"));
            CHK(g, hx_idx_c == 25 && hx_idx_k == 5 && g_hx.nacc == 2 && g_hx.st == 1);
            hx_step(); CHK(g, hx_color_n == 0 && hx_create_n == 0);   /* noch nicht geladen: warten */
            res_ready = 1; hx_step();
            CHK(g, hx_color_n == 1 && hx_color_v == 2 && hx_player[0xe68] == 0); /* v82: kein Byte im ccCharacter */
            CHK(g, hx_prm_n == 1 && hx_create_n == 2 && !strcmp(hx_create_names, "acc_hat01@0;acc_mask02@x;") && !strcmp(hx_create_att, "8itbbod1"));
            CHK(g, hx_refresh_n == 1 && g_hx.attached && g_hx.st == 3); /* v85: Waechter */
            CHK(g, *(int32_t *)(hx_pm + 0x32e0) == 0 && *(int32_t *)(hx_pm + 0x18) == 25); /* v83: Seite 0 wie 0x950f44; v84: Figur 0 -> 25 */
            acc_arr[0] = acc_a; acc_arr[2] = acc_b; *(int32_t *)(acc_a + 0xe4) = 1; *(int32_t *)(acc_b + 0xe8) = 1;
            hx_step(); CHK(g, hx_color_n == 1 && hx_create_n == 2 && g_hx.st == 3 && g_hx.wn == 2); /* nur einmal */
            CHK(g, g_hx.wsig == (2ull | (4ull << 6)));                                  /* Merker e0/e4/e8 je Platz */
            {   /* v86: fremdes ClearAccesory fuer (0, 25) wird uebersprungen, eigenes/anderes nicht */
                int cl0 = hx_clear_n;
                CHK(g, nh_acc_clear(mgr, 0, 25, mem + 0x5f396a) == 1 && g_acc_clear_blocked == 1);
                CHK(g, nh_acc_clear(mgr, 0, 26, mem + 0x5f396a) == 0 && nh_acc_clear(mgr, 1, 25, mem + 0x5f396a) == 0);
                CHK(g, nh_acc_clear(mgr, 0, 25, (uint8_t *)(uintptr_t)0x10) == 0);   /* aus der DLL: durchlassen */
                g_fl.leaving = 1; CHK(g, nh_acc_clear(mgr, 0, 25, mem + 0x5f396a) == 0); g_fl.leaving = 0;
                *(uint8_t **)(hx_player + 0x208) = hx_mdlobj; CHK(g, nh_acc_clear(mgr, 0, 25, mem + 0x5f396a) == 0); /* Abbau */
                *(uint8_t **)(hx_player + 0x208) = hx_pm;
                g_hx.wtick -= 1000; CHK(g, nh_acc_clear(mgr, 0, 25, mem + 0x5f396a) == 0); g_hx.wtick += 1000;
                CHK(g, hx_clear_n == cl0);
                printf("  v86 ClearAccesory-Haken: fremd abgefangen %d\n", g_acc_clear_blocked);
            }
            /* v85 Waechter: Felder verstellt -> zurueck; Zahl 2 -> 0 -> neu anhaengen (vorher abnehmen) */
            *(int32_t *)(hx_pm + 0x32e0) = -1; *(int32_t *)(hx_pm + 0x18) = 0;
            hx_step(); CHK(g, *(int32_t *)(hx_pm + 0x32e0) == 0 && *(int32_t *)(hx_pm + 0x18) == 25 && g_hx.st == 3);
            acc_arr[0] = acc_arr[2] = NULL;
            hx_step(); CHK(g, g_hx.st == 2 && g_hx.wreatt == 1);
            hx_step(); CHK(g, hx_clear_n == 3 && hx_create_n == 4 && g_hx.st == 3 && g_hx.attached); /* v89: + alter Eintrag (je Anhaengen) */
            {   /* v89: gleich nach dem Anhaengen leer (Bild 3) -> nochmal; Kampf: alter Eintrag vor dem Anhaengen weg */
                int w0 = g_hx.wreatt, c0 = hx_create_n;
                acc_arr[0] = NULL; acc_arr[2] = NULL;
                hx_step(); hx_step(); CHK(g, g_hx.st == 3);      /* Bild 1/2: noch abwarten */
                hx_step(); CHK(g, g_hx.st == 2 && g_hx.wreatt == w0 + 1);
                hx_step(); CHK(g, hx_create_n == c0 + 2 && g_hx.st == 3);
                static uint8_t kobj2[0x131d10 + 0x20];
                int spend = g_nb.pending, cl = hx_clear_n;
                g_nb.pending = 3; g_acc_logs = 0;
                nh_acc_attach(kobj2, 0, 0, NULL);                 /* Figur 25 hat Eintrag (Seite 0) -> entfernen */
                CHK(g, hx_clear_n == cl + 1 && hx_clear_c == 25 && *(int32_t *)(kobj2 + 0x131d10) == 1);
                *(int32_t *)(g_team_raw[0] + TEAM_CUST) = -1;
                nh_acc_attach(kobj2, 0, 0, NULL); CHK(g, hx_clear_n == cl + 1); /* ohne Anpassung: nichts */
                *(int32_t *)(g_team_raw[0] + TEAM_CUST) = 1;
                g_nb.pending = spend;
                printf("  v89 Zubehoer: alter Eintrag entfernt, leer nach Anhaengen -> neu\n");
            }
            for (int q = 0; q < 12; q++) { hx_create_names[0] = 0; acc_arr[0] = acc_a; hx_step(); acc_arr[0] = NULL; hx_step(); hx_step(); }
            CHK(g, g_hx.st == 9 && g_hx.wreatt == HX_REATT + 1);  /* begrenzt */
            printf("  v85 Zubehoer-Waechter: Neuanhaengen %d, Abnehmen %d\n", g_hx.wreatt, hx_clear_n);
            hx_clear_n = 0; hx_create_n = 2; hx_color_n = 1; hx_create_names[0] = 0;
            /* neue Szene, gleiche Figur: Dateien bleiben, Zubehoer erst ab, dann neu */
            hx_scene(); CHK(g, hx_clear_n == 1 && hx_clear_c == 25 && !g_hx.attached);
            res_loads[0] = 0; hx_step(); hx_step();
            CHK(g, res_loads[0] == 0 && res_unload_n == ul0 && hx_create_n == 4 && hx_color_n == 2);
            /* anderer Anfuehrer ohne Farbe/Anpassung: alte Dateien entladen, nichts gesetzt */
            hx_scene(); *(int32_t *)(g_team_raw[0] + TEAM_COLOR) = 0; *(int32_t *)(g_team_raw[0] + TEAM_CUST) = -1;
            hx_step();
            CHK(g, g_hx.st == 9 && res_unload_n == ul0 + 0 && hx_create_n == 4);
            /* Farbe gewaehlt, Datei fehlt: Grundfarbe, kein Laden */
            hx_scene(); *(int32_t *)(g_team_raw[0] + TEAM_COLOR) = 1; hx_exists_ret = 0; res_loads[0] = 0;
            hx_step(); CHK(g, g_hx.st == 9 && res_loads[0] == 0 && hx_color_n == 2);
            hx_exists_ret = 1;
            /* Farbe 1 -> andere Datei: alte 3 entladen, neue geladen */
            hx_scene(); hx_step();
            CHK(g, res_unload_n == ul0 + 3 && !strcmp(res_loads, "data/spc/8itbbod1_col2.xfbin;"));
            hx_step(); CHK(g, hx_color_n == 3 && hx_color_v == 1 && hx_create_n == 4);
            /* Hub-Figur ist nicht der Team-Anfuehrer: Grundfarbe */
            hx_scene(); g_hub_costume = 0; hx_step(); CHK(g, g_hx.color == 0 && g_hx.cust == -1);
            /* Figur-Objekt fehlt: nach 600 Bildern aus */
            hx_scene(); *(uint8_t **)(hx_castbuf + 0x70) = NULL;
            for (int q = 0; q < 600; q++) hx_step();
            CHK(g, g_hx.st == 9);
            hx_unload_all();
            g_fl.leaving = fl_leave;
            put_jmp(mem + RVA_CAST_FIND, (void *)f_castfind);
            *(uint8_t **)(mem + 0x21d7490) = sv_gm; *(uint8_t **)(mem + 0x21d75c0) = NULL; *(uint8_t **)(mem + 0x21d75f0) = NULL;
            *(uint8_t **)(mem + 0x21d75e8) = NULL; *(uint8_t **)(mem + 0x21d75e0) = NULL;
            memcpy(g_team_id, sid, sizeof sid); memcpy(g_team_raw_ok, sok, sizeof sok); memcpy(g_team_cos, scos, sizeof scos);
            memcpy(g_team_raw, sraw, sizeof sraw); memcpy(g_hub_code, shcode, 8); g_hub_chara = shc; g_hub_costume = shk;
            memset(&g_hx, 0, sizeof g_hx);
            printf("  v81 Hub-Figur Farbe + Zubehoer: ok\n");
        }
        /* Speichern + Laden */
        g_team_id[1] = nb_pool[kks].id; g_team_cos[1] = 1; inv_save();
        memset(g_team_id, 0, sizeof g_team_id); g_inv_loaded = 0; inv_load();
        CHK(g, g_team_id[0] == 46 && g_team_cos[0] == 2 && g_team_id[1] == nb_pool[kks].id && g_team_cos[1] == 1 && !g_team_id[2]);
        memset(g_team_id, 0, sizeof g_team_id); memset(g_team_cos, 0, sizeof g_team_cos);
        memcpy(g_nj_cards, sv_cards, sizeof sv_cards); memcpy(g_nj_awake, sv_awake, sizeof sv_awake);
        g_nh_param[0] = sv_p0; g_nh_param[1] = sv_p1; g_area_push = 0; g_nb.resume = 0;
        nh_pick_hub_demo(sv_chara, sv_cos); g_nh_stage = sv_stage; inv_save();
        printf("  Team-Formation: %d\n", g); ok &= g;
    }

    {   /* v73c: eigener Auswahl-Hintergrund, wenn die Eigenschaft fehlt */
        int g = 1;
        printf("--- 21. v73c Team-Formation-Hintergrund\n");
        uint8_t sv_node[0x30]; memcpy(sv_node, bg_node, sizeof sv_node);
        memset(bg_node, 0, sizeof bg_node); /* Eigenschaft fehlt (Halter NULL) */
        put_jmp(mem + RVA_BG_CTOR, (void *)f_bg_ctor);
        *(int *)(mem + RVA_BG_PRIO) = 7;
        int rem0 = removed_count; f_bg_ctor_n = 0; f_bg_del_n = 0;
        tf_bg_create();
        CHK(g, g_tf_bg && f_bg_ctor_n == 1 && f_bg_prio == 7 && !strcmp(f_bg_ctrl, "ccUiBattleModeSelectBg::Ctrl"));
        tf_bg_free();
        CHK(g, !g_tf_bg && f_bg_del_n == 1 && removed_count == rem0 + 1);
        tf_bg_free(); /* zweimal: nichts */
        CHK(g, f_bg_del_n == 1 && removed_count == rem0 + 1);
        memcpy(bg_node, sv_node, sizeof sv_node);
        tf_bg_create(); /* vorhanden -> kein eigener */
        CHK(g, !g_tf_bg && f_bg_ctor_n == 1);
        printf("  Hintergrund: %d\n", g); ok &= g;
    }
    {   /* v75: Titel frei nur in Ninja Heroes, Online Profil startet wie Team-Formation */
        int g = 1, sv = g_nh_stage;
        printf("--- 23. v75 Online Profil / Titel\n");
        g_nh_stage = NH_DEMO;
        CHK(g, nh_coll_owned(NULL, 1, NULL, NULL) == (void *)1 && nh_coll_owned(NULL, 7, NULL, NULL) == NULL &&
               nh_coll_owned(NULL, 3, NULL, NULL) == NULL);
        g_nh_stage = NH_OFF;
        CHK(g, nh_coll_owned(NULL, 1, NULL, NULL) == NULL);
        /* v75c: Online Profil = Karten-Ansicht, C -> Bearbeiten 0x1c1, zurueck -> Karte, Q (Zustand 0) -> Hub */
        *(void **)(mem + RVA_NETMGR) = NULL; /* v75d: wird angelegt */
        put_jmp(mem + RVA_NETMGR_CREATE, (void *)f_net_create); nc_mem = mem;
        /* v75f: Rang-Tabelle leer -> NetRankParam laden, Karte erst danach */
        *(uint8_t **)(fake_net + NET_RANK_TAB) = nc_rank;
        put_jmp(mem + RVA_GAME_ALLOC, (void *)f_nc_alloc); put_jmp(mem + RVA_LOADER_CTOR, (void *)f_nc_ldctor);
        put_jmp(mem + RVA_LOADER_ADD, (void *)f_nc_ldadd); put_jmp(mem + RVA_LOADER_READY, (void *)f_nc_ldready);
        put_jmp(mem + RVA_NET_RANK_LOAD, (void *)f_nc_rankload);
        put_jmp(mem + 0x72b8d0, (void *)f_nc_fl_new); put_jmp(mem + 0xc0fb10, (void *)f_nc_fl_req); put_jmp(mem + 0xc0f9a0, (void *)f_nc_fl_ok);

        put_jmp(mem + RVA_NETCARD_GET, (void *)f_nc_get); put_jmp(mem + RVA_NETCARD_OWN, (void *)f_nc_own);
        put_jmp(mem + RVA_NETCARD_DEFAULT, (void *)f_nc_own); put_jmp(mem + RVA_NETCARD_OPEN, (void *)f_nc_open);
        put_jmp(mem + RVA_NETCARD_INPUT, (void *)f_nc_input); put_jmp(mem + RVA_NETCARD_ENDED, (void *)f_nc_ended);
        sc_index_ret = -1;
        *(uint8_t **)(nc_card + 0xa8) = nc_stats; *(int32_t *)(nc_stats + 0x60) = 0; /* v84: Online-Werte, KP 0 */
        g_tf.kind = 1; g_tf.pending = 3;
        CHK(g, op_start(*(void **)(mem + RVA_SCENE_MGR_PTR)) == 1 && g_op.mode == 3 && nc_ld_add == 1 && nc_open == 0 && g_tf.pushed);
        g_nh_stage = NH_TEAM;
        op_update(*(void **)(mem + RVA_SCENE_MGR_PTR));
        CHK(g, g_op.mode == 3 && nc_open == 0);
        nc_ld_ready = 1;
        op_update(*(void **)(mem + RVA_SCENE_MGR_PTR));
        CHK(g, g_op.mode == 3 && nc_open == 0 && nc_fl_req == 2); /* Flash-Dateien noch nicht da */
        nc_fl_ok = 1;
        op_update(*(void **)(mem + RVA_SCENE_MGR_PTR));
        CHK(g, *(void **)(nc_card + 0x2d8) == nc_card && nc_get_early == 0);
        CHK(g, g_op.card == nc_card && g_op.mode == 1 && nc_setup == 2 && nc_rank_load == 1 && nc_own == 1 && nc_input == 1 && net_created == 1 && nc_open == 1);
        g_nh_stage = NH_TEAM;
        op_update(*(void **)(mem + RVA_SCENE_MGR_PTR)); op_update(*(void **)(mem + RVA_SCENE_MGR_PTR));
        CHK(g, nc_upd == 2 && g_op.mode == 1);
        CHK(g, *(int32_t *)(nc_stats + 0x60) == g_kp); /* v84: Rang der Karte aus den Ninja-Heroes-KP */
        *(int32_t *)(nc_card + 0x54) = 1;
        op_update(*(void **)(mem + RVA_SCENE_MGR_PTR));
        CHK(g, g_op.mode == 2 && nc_input == 0 && *(uint8_t **)(mem + RVA_NETCARD_EDITREF) == nc_card && *(int32_t *)(nc_card + 0x54) == 0);
        op_update(*(void **)(mem + RVA_SCENE_MGR_PTR));
        CHK(g, nc_upd == 3); /* waehrend Bearbeiten keine Karten-Updates */
        op_after();
        CHK(g, g_op.mode == 1 && nc_input == 1 && g_tf.kind == 1);
        *(int32_t *)(nc_card + 0x288) = 0;
        op_update(*(void **)(mem + RVA_SCENE_MGR_PTR));
        CHK(g, g_op.card == NULL && g_tf.kind == 0 && nc_input == 0 && g_nb.resume && g_area_push);
        g_area_push = 0; g_nb.resume = 0;
        /* v75e: beschaeftigte Karte wird nicht angefasst, danach erneut oeffnen klappt */
        *(int32_t *)(nc_card + 0x288) = 3;
        CHK(g, op_start(*(void **)(mem + RVA_SCENE_MGR_PTR)) == 0 && nc_open == 1 && g_op.card == NULL);
        *(int32_t *)(nc_card + 0x288) = 0;
        CHK(g, op_start(*(void **)(mem + RVA_SCENE_MGR_PTR)) == 1 && nc_open == 2 && g_op.mode == 1);
        memset(&g_op, 0, sizeof g_op); *(int32_t *)(nc_card + 0x288) = 0; g_tf.kind = 0;
        g_nh_stage = sv;
        printf("  v75: %d\n", g); ok &= g;
    }
    {   /* v74: Erwachsene als Hub-Figur, Ninjas-Liste = alle, Team-Platz roh */
        int g = 1;
        printf("--- 22. v74 Erwachsene / alle Ninjas / Anpassungen\n");
        int itc = nj_find("2itc");
        nh_pick_hub_demo(nb_pool[itc].id, 0);
        CHK(g, !strcmp(g_hub_code, "2itc") && !strcmp(g_hub_demo, "nh_hub_2itc") && fl_motion()->run > 3.0f);
        CHK(g, fl_run_speed() > 3.0f && strstr(fl_motion()->walk_anm, "2itcnhwlk0"));
        nh_pick_hub_demo(nb_pool[itc].id, 3);
        printf("  Itachi Kostuem 3: %s\n", g_hub_demo);
        nh_pick_hub_demo(46, 0);
        CHK(g, !strcmp(g_hub_code, "1nrt") && fl_run_speed() > 10.0f);
        CHK(g, NJ_ALL_N > 150 && nj_count(1) == NJ_ALL_N && nj_find("7brt") >= NB_POOL_N && nj_id(nj_find("7brt")) == 159);
        int brt = nj_find("7brt");
        g_nj_cards[brt] = 5; g_nj_awake[brt] = 0; inv_save();
        g_nj_cards[brt] = 0; g_inv_loaded = 0; inv_load();
        CHK(g, g_nj_cards[brt] == 5 && !nj_awake(brt));
        /* Team-Platz roh speichern/laden */
        g_team_id[0] = 46; g_team_cos[0] = 0; g_team_raw_ok[0] = 1;
        for (int b = 0; b < TEAM_SLOT; b++) g_team_raw[0][b] = (uint8_t)(b * 7);
        *(int32_t *)g_team_raw[0] = 46;
        inv_save(); memset(g_team_raw, 0, sizeof g_team_raw); g_team_raw_ok[0] = 0; g_inv_loaded = 0; inv_load();
        CHK(g, g_team_raw_ok[0] && *(int32_t *)g_team_raw[0] == 46 && g_team_raw[0][0x6f] == (uint8_t)(0x6f * 7));
        memset(g_team_id, 0, sizeof g_team_id); memset(g_team_raw_ok, 0, sizeof g_team_raw_ok); inv_save();
        printf("  v74: %d\n", g); ok &= g;
    }
    {   /* v73: Ninjas-Menue-Musik */
        int g = 1;
        printf("--- 20. v73 Ninjas-Musik\n");
        *(void **)(mem + RVA_BGM_MGR_PTR) = fake_bgm;
        memset(&g_bgm, 0, sizeof g_bgm); g_mm_nocheck = 1;
        bgm_play(); int p0 = bgm_play_n;
        CHK(g, g_bgm.on && *(int32_t *)(fake_bgm + 0x84) == NH_BGM_CUE);
        bgm_ninjas(1);
        CHK(g, g_bgm.ninjas && *(int32_t *)(fake_bgm + 0x84) == NH_BGM_NINJAS && bgm_play_n == p0 + 1);
        bgm_play(); /* Gebietswechsel o. ae. darf sie nicht ueberschreiben */
        CHK(g, *(int32_t *)(fake_bgm + 0x84) == NH_BGM_NINJAS && bgm_play_n == p0 + 1);
        g_it.kind = 1; it_free();
        CHK(g, !g_bgm.ninjas && *(int32_t *)(fake_bgm + 0x84) == NH_BGM_CUE && bgm_play_n == p0 + 2);
        bgm_ninjas(1); bgm_stop();
        CHK(g, !g_bgm.on && !g_bgm.ninjas && *(int32_t *)(fake_bgm + 0x84) == -1);
        bgm_ninjas(1); /* Hub-Musik aus -> nichts */
        CHK(g, !g_bgm.ninjas && *(int32_t *)(fake_bgm + 0x84) == -1);
        /* v82: Online Profil - Karte offen -> Cue 219 (Hub-Musik vorher aus), doppelt -> kein Neustart,
           zurueck im Hub -> BGM_adv00; bgm_stop stoppt auch 219 */
        int p1 = bgm_play_n;
        bgm_profil("offen");
        CHK(g, *(int32_t *)(fake_bgm + 0x84) == NH_BGM_PROFIL && bgm_play_n == p1 + 1);
        bgm_profil("nach Bearbeiten");
        CHK(g, bgm_play_n == p1 + 1);
        bgm_play();
        CHK(g, g_bgm.on && *(int32_t *)(fake_bgm + 0x84) == NH_BGM_CUE && bgm_play_n == p1 + 2);
        bgm_profil("offen"); g_bgm.on = 1; bgm_stop();
        CHK(g, *(int32_t *)(fake_bgm + 0x84) == -1);
        printf("  Ninjas-Musik: %d\n", g); ok &= g;
    }
    {   /* v73: Testhilfe 40 Itachi-Karten nach jedem Laden */
        int g = 1, i = nj_find("2itc");
        printf("--- 19. v73 Itachi-Testkarten\n");
        g_nj_cards[i] = 3; g_inv_loaded = 0; inv_load();
        CHK(g, i >= 0 && g_nj_cards[i] >= NJ_CARDS_NEED);
        printf("  Itachi-Karten: %d\n", g); ok &= g;
    }
    {   /* v88: Online-Hub Schritt 1 */
        int g = 1;
        printf("--- 20. v88 Online-Hub (Steam-Lobby, Spieler anzeigen)\n");
        g_op_resolve = fs_resolve;
        memset(&g_ops, 0, sizeof g_ops); memset(&g_onl, 0, sizeof g_onl);
        for (int i = 0; i < OP_MAX; i++) g_onl.peer[i].np = -1;
        /* a) kein Server da -> anlegen, Lobby-Daten + Rich Presence */
        fs_list_n = 0; fs_done_after = 3;
        op_run(1, 1);
        CHK(g, g_ops.ok && g_onl.st == OPL_LIST && fs_list_req_n == 1 && fs_filter_ok == 1);
        op_run(3, 1); CHK(g, g_onl.st == OPL_LIST);                       /* Antwort noch nicht da */
        op_run(1, 1); CHK(g, g_onl.st == OPL_CREATE && fs_create_n == 1 && fs_cb_expected == 510);
        op_run(5, 1);
        CHK(g, g_onl.st == OPL_IN && g_onl.lobby == fs_created_lobby && strstr(fs_lobby_data, "nh_hub=" OP_PROTO ";") && strstr(fs_lobby_data, "nh_srv=1;"));
        CHK(g, strtoull(fs_rp, NULL, 10) == fs_created_lobby);
        op_leave("Test"); CHK(g, fs_left == fs_created_lobby && !fs_rp[0] && g_onl.st == OPL_OFF);
        /* b) Liste: die vollste mit Platz (voll wird uebersprungen) */
        fs_list_n = 3; fs_list_members[0] = 5; fs_list_members[1] = 100; fs_list_members[2] = 40; fs_done_after = 0;
        op_run(3, 1);
        CHK(g, fs_join_n == 1 && fs_joined == fs_list_ids[2] && g_onl.st == OPL_IN && g_onl.lobby == fs_list_ids[2]);
        op_leave("Test");
        /* c) Beitritt abgelehnt -> warten, danach diesen Server meiden */
        fs_join_resp = 2; op_run(3, 1);
        CHK(g, g_onl.st == OPL_WAIT && g_onl.bad == fs_list_ids[2]);
        fs_join_resp = 1; op_run(OP_RETRY_FR + 3, 1);
        CHK(g, g_onl.st == OPL_IN && g_onl.lobby == fs_list_ids[0]);       /* naechstvollste */
        op_leave("Test");
        /* d) Freund im Hub -> zuerst zu ihm */
        fs_friends = 1; snprintf(fs_friend_rp, sizeof fs_friend_rp, "%llu", (unsigned long long)0x1860000000000c07ull);
        int lr = fs_list_req_n; op_run(2, 1);
        CHK(g, fs_joined == 0x1860000000000c07ull && fs_list_req_n == lr && g_onl.st == OPL_IN);
        fs_friends = 0;
        /* e) Mitglieder: ich + Lightning -> Spieler angelegt, Sitzung angenommen, Name */
        fs_nmembers = 2; fs_members[0] = FS_ME; fs_members[1] = 0x1100001000000002ull;
        g_onl.members_t = 0; int acc0 = fs_accept_n; op_run(1, 1);
        OpPeer *pp = op_find(0x1100001000000002ull);
        CHK(g, pp && !strcmp(pp->name, "Lightning") && fs_accept_n == acc0 + 1 && !op_find(FS_ME));
        /* f) Senden: 10/s an jedes Mitglied, Inhalt = eigener Zustand */
        g_area = AREA_KONOHA; g_fl.x = 120; g_fl.y = -340; g_fl.z = 15; g_fl.yaw = 33; g_fl.moving = 2; g_kp = 900;
        g_hub_chara = 47; g_hub_costume = 2; strcpy(g_hub_code, "1ssk");
        int s0 = fs_send_n; op_run(60, 1);
        OpPos *sp = (OpPos *)fs_last_pkt;
        CHK(g, fs_send_n - s0 == 10 && fs_last_to == 0x1100001000000002ull && sp->magic == OP_MAGIC && sp->area == AREA_KONOHA &&
               sp->move == 2 && sp->chara == 47 && sp->costume == 2 && sp->x == 120 && sp->y == -340 && sp->kp == 900);
        op_run(OP_SEND_FR, 0); CHK(g, ((OpPos *)fs_last_pkt)->area == OP_AREA_AWAY);   /* im Laden: weg */
        /* g) Empfangen -> Figur laden, anlegen, bewegen */
        OpPos m; memset(&m, 0, sizeof m); m.magic = OP_MAGIC; m.type = OPM_POS; m.area = AREA_KONOHA; m.seq = 1;
        m.chara = 46; m.costume = 2; m.x = 500; m.y = 600; m.z = 10; m.yaw = 90;
        uint8_t *castbuf = calloc(1, 0x100); op_created[99] = 0;
        strcpy(g_hub_code, "1ssk"); /* eigene Figur existiert? -> nb_cast(g_hub_code) ueber castfind_ok */
        castfind_ok = 1; res_ready = 0; res_loads[0] = 0; res_unloads[0] = 0;
        fs_queue(0x1100001000000002ull, &m); op_run(1, 1);
        int pi = op_index(pp);
        CHK(g, pp->has_pos && pp->av == OPA_LOAD && !strcmp(pp->code, "1nrt") && !strcmp(pp->model, "opnr") && fs_release_n >= 1);
        CHK(g, strstr(res_loads, "data/spc/opnrbod1.xfbin;") && strstr(res_loads, "data/rpg/1nrtbod1r.xfbin;") &&
               strstr(res_loads, "data/rpg/nh_1nrtrun.xfbin;") && strstr(res_loads, "data/spc/1nrtbod1c.xfbin;") &&
               strstr(res_loads, "data/rpg/nh_1nrtwlk.xfbin;"));
        res_ready = 1; op_run(2, 1);
        char want[96]; snprintf(want, sizeof want, "nhop%02d|data/spc/opnrbod1.xfbin|opnrbod1", pi);
        CHK(g, pp->av == OPA_LIVE && !strcmp(op_create_args, want) && op_created[pi] && strstr(op_motion_last, "1nrtnut0"));
        m.seq = 2; m.x = 520; m.move = 2; fs_queue(0x1100001000000002ull, &m); op_run(1, 1);
        CHK(g, strstr(op_motion_last, "nh_1nrtrun.xfbin|1nrtnhrun0") && op_mv[0] > 500 && op_mv[0] < 520);
        op_run(40, 1); CHK(g, fabsf(op_mv[0] - 520) < 0.5f && op_mv[1] == 600);
        m.seq = 1; m.x = 9999; fs_queue(0x1100001000000002ull, &m); op_run(1, 1);  /* alte Nachricht: nichts */
        CHK(g, pp->p.x == 520);
        /* h) Pose: Symbol an, Sieger-Animation, Halten; Ende -> Symbol aus */
        int in0 = op_icon_new; m.seq = 3; m.move = 0; m.pose = 1; m.pose_var = 1; fs_queue(0x1100001000000002ull, &m); op_run(1, 1);
        CHK(g, op_icon_new == in0 + 1 && strstr(op_motion_last, "1nrtbod1c.xfbin|1nrtwin10"));
        int w = pose_find("1nrt"); op_run(nh_win[w].w1 * 2, 1);
        CHK(g, strstr(op_motion_last, "1nrtwin11") != NULL);
        int id0 = op_icon_del; m.seq = 4; m.pose = 0; fs_queue(0x1100001000000002ull, &m); op_run(1, 1);
        CHK(g, op_icon_del == id0 + 1 && strstr(op_motion_last, "1nrtnut0"));
        /* i) Stage neu -> wieder anlegen */
        op_created[pi] = 0; op_scene_reset(); int cn0 = op_create_n; op_run(2, 1);
        CHK(g, op_create_n == cn0 + 1 && pp->av == OPA_LIVE);
        /* j) Herausforderer meiden die Figur eines Online-Spielers */
        CHK(g, nbs_code_used("1nrt", -1) && op_code_used("1nrt") && !op_code_used("2kks"));
        /* k) keine Daten mehr -> weg + Dateien entladen (ausser eigene Figur) */
        int dl0 = op_del_n; res_unloads[0] = 0; op_run(OP_TIMEOUT_FR, 1);
        CHK(g, pp->av == OPA_NONE && op_del_n == dl0 + 1 && !op_created[pi] && strstr(res_unloads, "data/spc/opnrbod1.xfbin;"));
        /* l) Spieler verlaesst den Server -> entfernt + Sitzung zu */
        fs_nmembers = 1; g_onl.members_t = 0; int cl0 = fs_close_n; op_run(1, 1);
        CHK(g, !op_find(0x1100001000000002ull) && fs_close_n == cl0 + 1);
        /* m) Figur ohne Hub-Szene -> keine Anzeige, kein Absturz */
        fs_nmembers = 2; g_onl.members_t = 0; op_run(1, 1); pp = op_find(0x1100001000000002ull);
        m.seq = 1; m.chara = 9999; fs_queue(0x1100001000000002ull, &m); op_run(3, 1);
        CHK(g, pp && pp->av == OPA_NONE && pp->av_tries == 3);
        /* n) Steam fehlt -> nichts */
        op_leave("Test"); memset(&g_ops, 0, sizeof g_ops); g_op_resolve = NULL;
        HMODULE hs = GetModuleHandleA("steam_api64.dll");
        if (!hs) { op_run(5, 1); CHK(g, !g_ops.ok && g_onl.st == OPL_OFF); }
        g_op_resolve = fs_resolve; memset(&g_ops, 0, sizeof g_ops); memset(&g_onl, 0, sizeof g_onl);
        free(castbuf);
        printf("  Online-Hub: %d (gesendet %d, Lobby-Aufrufe %d/%d/%d)\n", g, fs_send_n, fs_list_req_n, fs_create_n, fs_join_n); ok &= g;
    }
    printf(ok ? "ALLE TESTS OK\n" : "FEHLER\n");
    return !ok;
}
