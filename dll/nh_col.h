/* Ninja Heroes: Boden-, Wand- und Kamera-Kollision fuer den Freilauf in Storm-4-Konoha.
   Daten: nh_konoha_col.h (generiert aus den Storm-4-ModelHit-Daten, Weltkoordinaten in cm, z oben).
   Reines C ohne Spiel-/Windows-Abhaengigkeiten -> wird von der DLL und vom Offline-Test gleich benutzt.

   Boden:  hoechste Bodenflaeche unter (x, y), die nicht hoeher als z + COL_STEP_UP liegt (Bruecken/Ebenen richtig).
   Waende: zwei waagerechte Taster (Knie/Brust) von der alten zur neuen Position + Koerperradius gegen die steilen
           Figuren-Kollisionsdreiecke; bei Treffer Gleiten entlang der Wand, sonst Achsen einzeln.
   Kein Boden an der neuen Stelle (Kartenrand) oder zu hohe Stufe -> stehen bleiben.
   Hoehe: bis COL_SNAP_DOWN unter der Figur wird am Boden gehalten (Treppe/Gefaelle), tiefer -> fallen (Schwerkraft).
   Kamera: Sichtlinie Figur -> Kamera gegen die Kamera-Kollision; Rueckgabe = freier Anteil (1 = frei).
   v49: zwei Datensaetze - Konoha (nh_konoha_col.h) und Bandai-Warenhaus (nh_shop_col.h, eigene Szene mit eigenen
   Koordinaten) -> col_use(COL_SET_...) waehlt; alle Abfragen laufen ueber col_cur. */
#ifndef NH_COL_H
#define NH_COL_H
#include <math.h>
#include "nh_konoha_col.h"
#include "nh_shop_col.h"

#define COL_STEP_UP   45.0f
#define COL_SNAP_DOWN 40.0f
#define COL_RADIUS    30.0f
#define COL_PROBE_LO  40.0f
#define COL_PROBE_HI  110.0f
#define COL_GRAVITY   1.2f
#define COL_FALL_MAX  40.0f

typedef struct { float minx, miny, maxx, maxy; } ColBox2;
typedef struct { float minx, miny, minz, maxx, maxy, maxz; } ColBox3;
typedef struct {
    const float (*g)[9]; int gn; const float (*w)[9]; int wn; const float (*c)[9]; int cn;
    ColBox2 *gb; ColBox3 *wb, *cb; int ready;
    float cbox[4]; /* v49: Kamera-Auge bleibt in diesem Kasten (minx, miny, maxx, maxy; Laden: Raum ohne Tuer-Gang) */
} ColSet;
#define COL_CAMBOX_IN 20.0f /* Abstand des Auges von den Raumwaenden */
static ColBox2 col_gbox[NH_COL_GROUND_N], col_gbox_s[NH_SHOP_GROUND_N];
static ColBox3 col_wbox[NH_COL_WALL_N], col_wbox_s[NH_SHOP_WALL_N];
static ColBox3 col_cbox[NH_COL_CAM_N], col_cbox_s[NH_SHOP_CAM_N];
#define COL_SET_KONOHA 0
#define COL_SET_SHOP   1
static ColSet col_sets[2] = {
    {nh_col_ground, NH_COL_GROUND_N, nh_col_wall, NH_COL_WALL_N, nh_col_cam, NH_COL_CAM_N, col_gbox, col_wbox, col_cbox, 0,
     {-1e9f, -1e9f, 1e9f, 1e9f}},
    {nh_shop_ground, NH_SHOP_GROUND_N, nh_shop_wall, NH_SHOP_WALL_N, nh_shop_cam, NH_SHOP_CAM_N, col_gbox_s, col_wbox_s,
     col_cbox_s, 0, {NH_SHOP_CAMBOX_MINX, NH_SHOP_CAMBOX_MINY, NH_SHOP_CAMBOX_MAXX, NH_SHOP_CAMBOX_MAXY}}};
static ColSet *col_cur = &col_sets[COL_SET_KONOHA];

static float col_min3(float a, float b, float c) { float m = a < b ? a : b; return m < c ? m : c; }
static float col_max3(float a, float b, float c) { float m = a > b ? a : b; return m > c ? m : c; }

static void col_box3(const float *t, ColBox3 *b) {
    b->minx = col_min3(t[0], t[3], t[6]); b->maxx = col_max3(t[0], t[3], t[6]);
    b->miny = col_min3(t[1], t[4], t[7]); b->maxy = col_max3(t[1], t[4], t[7]);
    b->minz = col_min3(t[2], t[5], t[8]); b->maxz = col_max3(t[2], t[5], t[8]);
}

static void col_init(void) {
    int i;
    ColSet *c = col_cur;
    if (c->ready) return;
    for (i = 0; i < c->gn; i++) {
        const float *t = c->g[i];
        c->gb[i].minx = col_min3(t[0], t[3], t[6]); c->gb[i].maxx = col_max3(t[0], t[3], t[6]);
        c->gb[i].miny = col_min3(t[1], t[4], t[7]); c->gb[i].maxy = col_max3(t[1], t[4], t[7]);
    }
    for (i = 0; i < c->wn; i++) col_box3(c->w[i], &c->wb[i]);
    for (i = 0; i < c->cn; i++) col_box3(c->c[i], &c->cb[i]);
    c->ready = 1;
}
static void col_use(int set) { /* v49: Konoha oder Laden */
    col_cur = &col_sets[set == COL_SET_SHOP ? COL_SET_SHOP : COL_SET_KONOHA];
    col_init();
}

/* hoechster Boden an (x, y) mit z <= zmax; 1 = gefunden (Ergebnis in *out) */
static int col_ground(float x, float y, float zmax, float *out) {
    int i, found = 0;
    float best = -1e30f;
    for (i = 0; i < col_cur->gn; i++) {
        const ColBox2 *b = &col_cur->gb[i];
        if (x < b->minx || x > b->maxx || y < b->miny || y > b->maxy) continue;
        const float *t = col_cur->g[i];
        float ax = t[0], ay = t[1], az = t[2], bx = t[3], by = t[4], bz = t[5], cx = t[6], cy = t[7], cz = t[8];
        float d = (by - cy) * (ax - cx) + (cx - bx) * (ay - cy);
        if (fabsf(d) < 1e-3f) continue;
        float l1 = ((by - cy) * (x - cx) + (cx - bx) * (y - cy)) / d;
        float l2 = ((cy - ay) * (x - cx) + (ax - cx) * (y - cy)) / d;
        float l3 = 1.0f - l1 - l2;
        if (l1 < -1e-4f || l2 < -1e-4f || l3 < -1e-4f) continue;
        float z = l1 * az + l2 * bz + l3 * cz;
        if (z <= zmax && z > best) { best = z; found = 1; }
    }
    if (found) *out = best;
    return found;
}

/* Strecke p + s*dir (s in [0,1]) gegen Dreieck t (beidseitig, Moeller-Trumbore); 1 = Treffer bei *s */
static int col_seg_tri(const float *p, const float *dir, const float *t, float *s) {
    float e1x = t[3] - t[0], e1y = t[4] - t[1], e1z = t[5] - t[2];
    float e2x = t[6] - t[0], e2y = t[7] - t[1], e2z = t[8] - t[2];
    float px = dir[1] * e2z - dir[2] * e2y, py = dir[2] * e2x - dir[0] * e2z, pz = dir[0] * e2y - dir[1] * e2x;
    float det = e1x * px + e1y * py + e1z * pz;
    if (fabsf(det) < 1e-6f) return 0;
    float inv = 1.0f / det;
    float tx = p[0] - t[0], ty = p[1] - t[1], tz = p[2] - t[2];
    float u = (tx * px + ty * py + tz * pz) * inv;
    if (u < 0.0f || u > 1.0f) return 0;
    float qx = ty * e1z - tz * e1y, qy = tz * e1x - tx * e1z, qz = tx * e1y - ty * e1x;
    float v = (dir[0] * qx + dir[1] * qy + dir[2] * qz) * inv;
    if (v < 0.0f || u + v > 1.0f) return 0;
    float r = (e2x * qx + e2y * qy + e2z * qz) * inv;
    if (r < 0.0f || r > 1.0f) return 0;
    *s = r;
    return 1;
}

/* Wand zwischen (x0, y0) und (x1, y1) (plus Radius in Laufrichtung) auf Knie-/Brusthoehe ueber z?
   1 = blockiert, (*nx, *ny) = waagerechte Wandnormale (Einheitsvektor) */
static int col_wall(float x0, float y0, float z, float x1, float y1, float *nx, float *ny) {
    float dx = x1 - x0, dy = y1 - y0, len = sqrtf(dx * dx + dy * dy);
    int i, k, hit = -1;
    float best = 2.0f;
    if (len < 1e-4f) return 0;
    float ux = dx / len, uy = dy / len;
    float ex = x1 + ux * COL_RADIUS, ey = y1 + uy * COL_RADIUS;
    float dir[3] = {ex - x0, ey - y0, 0.0f};
    float bx0 = x0 < ex ? x0 : ex, bx1 = x0 < ex ? ex : x0, by0 = y0 < ey ? y0 : ey, by1 = y0 < ey ? ey : y0;
    for (k = 0; k < 2; k++) {
        float p[3] = {x0, y0, z + (k ? COL_PROBE_HI : COL_PROBE_LO)};
        for (i = 0; i < col_cur->wn; i++) {
            const ColBox3 *b = &col_cur->wb[i];
            float s;
            if (bx1 < b->minx || bx0 > b->maxx || by1 < b->miny || by0 > b->maxy || p[2] < b->minz || p[2] > b->maxz)
                continue;
            if (col_seg_tri(p, dir, col_cur->w[i], &s) && s < best) { best = s; hit = i; }
        }
    }
    if (hit < 0) return 0;
    {
        const float *t = col_cur->w[hit];
        float e1x = t[3] - t[0], e1y = t[4] - t[1], e1z = t[5] - t[2];
        float e2x = t[6] - t[0], e2y = t[7] - t[1], e2z = t[8] - t[2];
        float wx = e1y * e2z - e1z * e2y, wy = e1z * e2x - e1x * e2z;
        float wl = sqrtf(wx * wx + wy * wy);
        if (wl < 1e-6f) { wx = -ux; wy = -uy; } else { wx /= wl; wy /= wl; }
        if (wx * ux + wy * uy > 0.0f) { wx = -wx; wy = -wy; } /* Normale zeigt zur Figur */
        *nx = wx; *ny = wy;
    }
    return 1;
}

/* Versuch, um (dx, dy) zu gehen; 1 = gegangen. *walled = 1 wenn eine Wand blockiert (Normale in wnx/wny) */
static int col_try(float *x, float *y, float z, float dx, float dy, float *wnx, float *wny, int *walled) {
    float nx = *x + dx, ny = *y + dy, g;
    if (col_wall(*x, *y, z, nx, ny, wnx, wny)) { *walled = 1; return 0; }
    if (!col_ground(nx, ny, z + COL_STEP_UP, &g)) return 0; /* Kartenrand oder zu hohe Stufe */
    *x = nx; *y = ny;
    return 1;
}

/* Hoehe nachfuehren: am Boden halten oder fallen */
static void col_vertical(float x, float y, float *z, float *vz) {
    float g;
    if (!col_ground(x, y, *z + COL_STEP_UP, &g)) { *vz = 0.0f; return; }
    if (g >= *z - COL_SNAP_DOWN) { *z = g; *vz = 0.0f; return; }
    *vz -= COL_GRAVITY;
    if (*vz < -COL_FALL_MAX) *vz = -COL_FALL_MAX;
    *z += *vz;
    if (*z <= g) { *z = g; *vz = 0.0f; }
}

/* ein Bild: Bewegung (dx, dy) mit Wand-Gleiten, danach Hoehe. 1 = Position (x/y) geaendert */
static int col_move(float *x, float *y, float *z, float *vz, float dx, float dy) {
    float wnx = 0.0f, wny = 0.0f, a, b, d2 = dx * dx + dy * dy;
    float min2 = d2 * 0.04f; /* Ausweichbewegung nur, wenn sie >= 20 % der Eingabe ist (sonst Zeitlupen-Rutschen) */
    int walled = 0, w2 = 0, moved = 0;
    if (d2 > 1e-6f) {
        moved = col_try(x, y, *z, dx, dy, &wnx, &wny, &walled);
        if (!moved && walled) {
            float dot = dx * wnx + dy * wny;
            float sx = dx - dot * wnx, sy = dy - dot * wny;
            if (sx * sx + sy * sy > min2) moved = col_try(x, y, *z, sx, sy, &a, &b, &w2);
        }
        if (!moved && dx * dx > min2) moved = col_try(x, y, *z, dx, 0.0f, &a, &b, &w2);
        if (!moved && dy * dy > min2) moved = col_try(x, y, *z, 0.0f, dy, &a, &b, &w2);
    }
    col_vertical(*x, *y, z, vz);
    return moved;
}

/* Sichtlinie tgt -> eye: freier Anteil 0..1 bis zur ersten Kamera-Kollisionsflaeche */
static float col_camera(const float *tgt, const float *eye) {
    float dir[3] = {eye[0] - tgt[0], eye[1] - tgt[1], eye[2] - tgt[2]};
    float bx0 = tgt[0] < eye[0] ? tgt[0] : eye[0], bx1 = tgt[0] < eye[0] ? eye[0] : tgt[0];
    float by0 = tgt[1] < eye[1] ? tgt[1] : eye[1], by1 = tgt[1] < eye[1] ? eye[1] : tgt[1];
    float bz0 = tgt[2] < eye[2] ? tgt[2] : eye[2], bz1 = tgt[2] < eye[2] ? eye[2] : tgt[2];
    float best = 1.0f, s;
    int i;
    for (i = 0; i < col_cur->cn; i++) {
        const ColBox3 *b = &col_cur->cb[i];
        if (bx1 < b->minx || bx0 > b->maxx || by1 < b->miny || by0 > b->maxy || bz1 < b->minz || bz0 > b->maxz)
            continue;
        if (col_seg_tri(tgt, dir, col_cur->c[i], &s) && s < best) best = s;
    }
    for (i = 0; i < 2; i++) { /* v49: Kamera-Kasten (Ziel liegt im Raum; Auge hoechstens bis COL_CAMBOX_IN vor der Wand) */
        float lo = col_cur->cbox[i] + COL_CAMBOX_IN, hi = col_cur->cbox[2 + i] - COL_CAMBOX_IN;
        if (dir[i] < -1e-4f && tgt[i] + dir[i] * best < lo) best = tgt[i] > lo ? (lo - tgt[i]) / dir[i] : 0.0f;
        if (dir[i] > 1e-4f && tgt[i] + dir[i] * best > hi) best = tgt[i] < hi ? (hi - tgt[i]) / dir[i] : 0.0f;
    }
    return best;
}
#endif
