/* Diagnose v45: Laeufer allein simulieren (Bodenhoehe, Blick an Ecken) */
#include <stdio.h>
#include <math.h>
#include <string.h>
#include <stdint.h>
#include "../dll/nh_col.h"
#include "../dll/nh_walk_gen.h"
#define FL_PI 3.14159265f
static float fl_angdiff(float a, float b) { float d = fmodf(a - b, 360.0f); if (d > 180.0f) d -= 360.0f; if (d <= -180.0f) d += 360.0f; return d; }
#define WK_TURN 6.0f
typedef struct { int seg, z_ok; float t, x, y, z, yaw; } NhWalker;
static NhWalker W[NH_WALK_N];
static float seglen(const NhWalkDef *d, int seg) { const float *a = nh_walk_pt[d->first + seg], *b = nh_walk_pt[d->first + seg + 1]; return sqrtf((b[0]-a[0])*(b[0]-a[0])+(b[1]-a[1])*(b[1]-a[1])); }
int main(void) {
    col_init();
    for (int i = 0; i < NH_WALK_N; i++) { const NhWalkDef *d = &nh_walk_def[i]; NhWalker *w = &W[i]; float s = d->start; w->seg = 0;
        for (int k = 0; k < 4 * d->n; k++) { float L = seglen(d, w->seg); if (s <= L) break; s -= L; if (++w->seg >= d->n - 1) w->seg = 0; }
        w->t = s; const float *a = nh_walk_pt[d->first + w->seg], *b = nh_walk_pt[d->first + w->seg + 1];
        w->yaw = atan2f(b[1]-a[1], b[0]-a[0]) * 180.0f / FL_PI + 90.0f; w->z = a[2]; }
    int bad = 0, noground = 0, zfar = 0; float zmaxd = 0; static int cl[64][2], ncl; static float clm[64], clg[64], cln[64];
    for (int fr = 0; fr < 20000; fr++) for (int i = 0; i < NH_WALK_N; i++) {
        const NhWalkDef *d = &nh_walk_def[i]; NhWalker *w = &W[i];
        const float *a = nh_walk_pt[d->first + w->seg], *b = nh_walk_pt[d->first + w->seg + 1];
        float L = seglen(d, w->seg), px = w->x, py = w->y, pyaw = w->yaw; int pseg = w->seg;
        float want = L > 0.001f ? atan2f(b[1]-a[1], b[0]-a[0]) * 180.0f / FL_PI + 90.0f : w->yaw;
        float dy = fl_angdiff(want, w->yaw); if (dy > WK_TURN) dy = WK_TURN; if (dy < -WK_TURN) dy = -WK_TURN;
        w->yaw = fl_angdiff(w->yaw + dy, 0.0f);
        float f = cosf(fl_angdiff(want, w->yaw) * FL_PI / 180.0f);
        w->t += d->speed * (f > 0 ? f : 0);
        if (w->t >= L) { w->t = 0; for (int k = 0; k < d->n; k++) { if (++w->seg >= d->n - 1) w->seg = 0; if (seglen(d, w->seg) > 0.001f) break; } a = nh_walk_pt[d->first + w->seg]; b = nh_walk_pt[d->first + w->seg + 1]; L = seglen(d, w->seg); }
        float u = L > 0.001f ? w->t / L : 0; w->x = a[0] + (b[0]-a[0])*u; w->y = a[1] + (b[1]-a[1])*u;
        float g, guide = a[2] + (b[2]-a[2])*u; int ok = col_ground(w->x, w->y, guide + 100.0f, &g) || (w->z_ok && col_ground(w->x, w->y, w->z + COL_STEP_UP, &g));
        if (ok && fabsf(g - guide) > zmaxd) zmaxd = fabsf(g - guide); if (ok && fabsf(g - guide) > 80) {
            int cx = (int)floorf(w->x / 1000), cy = (int)floorf(w->y / 1000), q;
            zfar++;
            for (q = 0; q < ncl; q++) if (cl[q][0] == cx && cl[q][1] == cy) break;
            if (q == ncl && ncl < 64) { cl[ncl][0] = cx; cl[ncl][1] = cy; clm[ncl] = 0; ncl++; }
            if (q < 64 && fabsf(g - guide) > clm[q]) { clm[q] = fabsf(g - guide); clg[q] = g; cln[q] = guide; }
        }
        if (ok) { w->z = g; w->z_ok = 1; } else { w->z = guide; w->z_ok = 0; } if (!ok && noground++ < 8) printf("kein Boden: %s Bild %d (%.0f, %.0f, z %.0f) seg %d/%d\n", d->name, fr, w->x, w->y, w->z, w->seg, d->n);
        if (fr > 0) { float mx = w->x - px, my = w->y - py, m = sqrtf(mx*mx+my*my);
            if (m > 0.5f * d->speed) { float e = fl_angdiff(atan2f(my, mx)*180/FL_PI + 90, w->yaw);
                if (fabsf(e) > 61 && bad++ < 8) printf("Blick: %s Bild %d seg %d->%d e %.0f want %.0f yaw %.0f->%.0f m %.2f\n", d->name, fr, pseg, w->seg, e, want, pyaw, w->yaw, m); } }
    }
    printf("Blick falsch %d, ohne Boden %d, weit von Netzhoehe (>80 cm) %d von %d (max %.0f cm)\n", bad, noground, zfar,
           20000 * NH_WALK_N, zmaxd);
    for (int q = 0; q < ncl; q++) printf("  Feld (%d..%d m, %d..%d m): bis %.0f cm (Boden %.0f, Netz %.0f)\n", cl[q][0]*10, cl[q][0]*10+10, cl[q][1]*10, cl[q][1]*10+10, clm[q], clg[q], cln[q]);
    return 0;
}
