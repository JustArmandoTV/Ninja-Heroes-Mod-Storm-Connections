/* Offline-Test fuer dll/nh_col.h (gleicher Code wie in der DLL) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "nh_col.h"
#include "nh_konoha_col_test.h"

static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FEHLER: " __VA_ARGS__); printf("\n"); } } while (0)

/* Brute force ohne Boxen: kreuzt die Strecke a->b (Hoehe h ueber z) irgendeine Wand? */
static int crosses_wall(float x0, float y0, float x1, float y1, float zp) {
    float p[3] = {x0, y0, zp}, dir[3] = {x1 - x0, y1 - y0, 0}, s;
    for (int i = 0; i < col_cur->wn; i++) /* v49: aktueller Datensatz (Konoha oder Laden) */
        if (col_seg_tri(p, dir, col_cur->w[i], &s)) return 1;
    return 0;
}

static unsigned rs = 12345u;
static float rnd(void) { rs = rs * 1103515245u + 12345u; return ((rs >> 8) & 0xffff) / 65535.0f; }

/* zu Wegpunkten laufen, Haenger melden */
static int walk_to(float *x, float *y, float *z, float *vz, float tx, float ty, int maxf, const char *name) {
    int stuck = 0;
    float best = 1e30f;
    for (int f = 0; f < maxf; f++) {
        float dx = tx - *x, dy = ty - *y, d = sqrtf(dx * dx + dy * dy);
        if (d < 30) { printf("  erreicht %-22s (%.0f, %.0f) z=%.1f nach %d Bildern\n", name, *x, *y, *z, f); return 1; }
        float px = *x, py = *y, pz = *z, a0 = atan2f(dy, dx);
        static const float steer[] = {0, 0.44f, -0.44f, 0.87f, -0.87f, 1.31f, -1.31f, 1.75f, -1.75f};
        for (int k = 0; k < 9; k++) {
            float a = a0 + steer[k];
            if (col_move(x, y, z, vz, cosf(a) * 9.0f, sinf(a) * 9.0f)) break;
        }
        CHECK(isfinite(*x) && isfinite(*y) && isfinite(*z), "NaN");
        CHECK(!crosses_wall(px, py, *x, *y, pz + COL_PROBE_LO) && !crosses_wall(px, py, *x, *y, pz + COL_PROBE_HI),
              "Wand durchquert bei (%.1f,%.1f)->(%.1f,%.1f)", px, py, *x, *y);
        if (d < best - 1) { best = d; stuck = 0; } else if (++stuck > 150) break;
    }
    printf("  NICHT erreicht %-18s: steht bei (%.0f, %.0f) z=%.1f, Rest %.0f cm\n", name, *x, *y, *z, best);
    return 0;
}

int main(void) {
    col_init();
    /* 1. Bodenabfrage gegen Python */
    int n = sizeof nh_col_test_pts / sizeof nh_col_test_pts[0], ok = 0;
    for (int i = 0; i < n; i++) {
        const float *t = nh_col_test_pts[i];
        float g = 0;
        int f = col_ground(t[0], t[1], t[2], &g);
        if (f == (int)t[3] && (!f || fabsf(g - t[4]) < 0.05f)) ok++;
        else printf("  Abweichung (%.1f,%.1f,%.1f): C %d %.3f / Py %d %.3f\n", t[0], t[1], t[2], f, g, (int)t[3], t[4]);
    }
    printf("1. Bodenabfrage: %d/%d Punkte gleich wie Python\n", ok, n);
    CHECK(ok == n, "Bodenabfrage weicht ab");

    /* 2. Hauptstrasse: Tor -> Fluss -> Platz -> Hokage-Platz */
    printf("2. Weg Tor -> Hokage-Residenz\n");
    float x = 0, y = 1000, z = 0, vz = 0;
    CHECK(col_ground(x, y, z + COL_STEP_UP, &z) && fabsf(z) < 0.01f, "Startboden");
    const float wp[][2] = {{0, 6000}, {0, 12000}, {600, 20000}, {0, 24000}, {0, 27000}, {0, 30000}, {0, 33000},
                           {0, 38000}, {0, 41000}, {0, 43000}};
    const char *wn[] = {"Strasse Ende Gefaelle", "Kreuzung (Gebiet 2)", "Strasse Gebiet 3", "Fluss", "Platz Gebiet 3",
                        "Gasse", "Gebiet 4 Anfang", "Einkaufsstrasse", "Aufgang", "Hokage-Platz"};
    int reached = 0;
    for (int i = 0; i < 10; i++) reached += walk_to(&x, &y, &z, &vz, wp[i][0], wp[i][1], 6000, wn[i]);
    CHECK(reached == 10, "Wegpunkte");
    printf("   %d/10 Wegpunkte erreicht\n", reached);

    /* 3. Wand: vom Start nach Westen laufen */
    x = 0; y = 1000; z = 0; vz = 0;
    for (int f = 0; f < 400; f++) col_move(&x, &y, &z, &vz, -9, 0);
    printf("3. nach Westen gegen die Hauswand: steht bei x=%.1f (y=%.1f)\n", x, y);
    CHECK(x > -1200 && x < -800, "Westwand nicht wie erwartet");
    x = 0; y = 1000; z = 0; vz = 0;
    for (int f = 0; f < 400; f++) col_move(&x, &y, &z, &vz, 0, -9);
    printf("   nach Sueden zum Tor: steht bei y=%.1f (x=%.1f)\n", y, x);
    CHECK(y > -1300 && y < -900, "Tor-Grenze nicht wie erwartet");

    /* 4. Zufallslauf: nie durch Waende, immer Boden */
    x = 0; y = 1000; z = 0; vz = 0;
    float ang = 1.57f, minx = 1e9f, maxx = -1e9f, miny = 1e9f, maxy = -1e9f;
    int cross = 0, noground = 0, steps = 300000;
    for (int s = 0; s < steps; s++) {
        if (s % 40 == 0) ang += (rnd() - 0.5f) * 2.5f;
        float px = x, py = y, pz = z;
        int mv = col_move(&x, &y, &z, &vz, cosf(ang) * 9.0f, sinf(ang) * 9.0f);
        if (!mv) ang += 1.0f + rnd() * 2.0f;
        if (crosses_wall(px, py, x, y, pz + COL_PROBE_LO) || crosses_wall(px, py, x, y, pz + COL_PROBE_HI)) cross++;
        float g;
        if (!col_ground(x, y, z + 0.01f, &g) || !isfinite(z)) noground++;
        if (x < minx) minx = x; if (x > maxx) maxx = x; if (y < miny) miny = y; if (y > maxy) maxy = y;
    }
    printf("4. Zufallslauf %d Bilder: Wand durchquert %d, ohne Boden %d, Bereich x %.0f..%.0f y %.0f..%.0f\n",
           steps, cross, noground, minx, maxx, miny, maxy);
    CHECK(cross == 0 && noground == 0, "Zufallslauf");

    /* 5. Kamera */
    float tgt[3] = {0, 1000, 100}, eye[3] = {0, 550, 125};
    float fr = col_camera(tgt, eye);
    printf("5. Kamera am Start frei: %.3f\n", fr);
    CHECK(fr > 0.99f, "Startkamera verdeckt");
    float tgt2[3] = {-900, 1500, 100}, eye2[3] = {-1350, 1500, 125};
    fr = col_camera(tgt2, eye2);
    printf("   Kamera hinter Westwand: frei %.3f (-> %.0f cm statt 450)\n", fr, fr * 450);
    CHECK(fr < 0.9f, "Wand nicht erkannt");

    /* 6. v49: Bandai-Warenhaus - Konoha-Tuer erreichbar (vom Erscheinungspunkt und von der Strasse) */
    float g6;
    printf("6. Konoha-Tuer zum Bandai-Warenhaus (Eingang %.0f, %.0f, %.0f)\n", NH_DOOR_KONOHA_TO_X, NH_DOOR_KONOHA_TO_Y,
           NH_DOOR_KONOHA_TO_Z);
    CHECK(col_ground(NH_DOOR_KONOHA_FROM_X, NH_DOOR_KONOHA_FROM_Y, NH_DOOR_KONOHA_FROM_Z + COL_STEP_UP, &g6) &&
          fabsf(g6 - NH_DOOR_KONOHA_FROM_Z) < 60, "kein Boden am Erscheinungspunkt vor der Tuer");
    printf("   Boden vor der Tuer z=%.1f\n", g6);
    x = NH_DOOR_KONOHA_FROM_X; y = NH_DOOR_KONOHA_FROM_Y; z = g6; vz = 0;
    CHECK(walk_to(&x, &y, &z, &vz, NH_DOOR_KONOHA_TO_X, NH_DOOR_KONOHA_TO_Y, 300, "Ladentuer (raus->rein)"), "Tuer");
    x = -150; y = 33033; z = 425; vz = 0; /* Strassenmitte Gebiet 04 */
    col_vertical(x, y, &z, &vz);
    CHECK(walk_to(&x, &y, &z, &vz, NH_DOOR_KONOHA_TO_X, NH_DOOR_KONOHA_TO_Y, 600, "Ladentuer (Strasse)"), "Tuer Strasse");

    /* 7. v49: im Laden (eigener Datensatz) */
    col_use(COL_SET_SHOP);
    printf("7. Laden: Boden %d, Waende %d, Kamera %d\n", col_cur->gn, col_cur->wn, col_cur->cn);
    CHECK(col_ground(NH_DOOR_SHOP_FROM_X, NH_DOOR_SHOP_FROM_Y, 50, &g6) && fabsf(g6 - 2) < 0.5f, "Laden: kein Boden");
    x = NH_DOOR_SHOP_FROM_X; y = NH_DOOR_SHOP_FROM_Y; z = g6; vz = 0;
    CHECK(walk_to(&x, &y, &z, &vz, -150, -250, 300, "Ladentisch"), "Laden: Ladentisch");
    CHECK(walk_to(&x, &y, &z, &vz, NH_DOOR_SHOP_TO_X, NH_DOOR_SHOP_TO_Y, 300, "Ausgang"), "Laden: Ausgang");
    x = 0; y = -300; z = 2; vz = 0;
    cross = noground = 0; minx = miny = 1e9f; maxx = maxy = -1e9f;
    for (int s = 0; s < 100000; s++) {
        if (s % 40 == 0) ang += (rnd() - 0.5f) * 2.5f;
        float px = x, py = y, pz = z;
        if (!col_move(&x, &y, &z, &vz, cosf(ang) * 9.0f, sinf(ang) * 9.0f)) ang += 1.0f + rnd() * 2.0f;
        if (crosses_wall(px, py, x, y, pz + COL_PROBE_LO) || crosses_wall(px, py, x, y, pz + COL_PROBE_HI)) cross++;
        if (!col_ground(x, y, z + 0.01f, &g6) || !isfinite(z)) noground++;
        if (x < minx) minx = x; if (x > maxx) maxx = x; if (y < miny) miny = y; if (y > maxy) maxy = y;
    }
    printf("   Zufallslauf: Wand durchquert %d, ohne Boden %d, Bereich x %.0f..%.0f y %.0f..%.0f\n", cross, noground,
           minx, maxx, miny, maxy);
    CHECK(cross == 0 && noground == 0 && minx >= -500 && maxx <= 500 && miny >= -900 && maxy <= 100, "Laden-Zufallslauf");
    float tgt7[3] = {0, -300, 102}, eye7[3] = {0, -1300, 230};
    fr = col_camera(tgt7, eye7);
    printf("   Kamera 10 m hinter der Figur Richtung Tuer: frei %.3f\n", fr);
    CHECK(fr < 0.95f, "Laden: Kamera ohne Wand");
    col_use(COL_SET_KONOHA);
    CHECK(col_ground(0, 1000, 100, &g6), "zurueck auf Konoha: kein Boden am Start");

    printf(fails ? "\n%d FEHLER\n" : "\nALLE TESTS OK\n", fails);
    return fails != 0;
}
