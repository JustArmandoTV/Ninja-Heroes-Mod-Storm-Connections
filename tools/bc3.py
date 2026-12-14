"""Genauerer DXT5/BC3-Kompressor (numpy), besser als der einfache Pillow-Encoder.

Farbe: Hauptachse (PCA, alpha-gewichtet) -> Endpunkte -> 565 -> Indizes -> Least-Squares-Nachoptimierung (2x).
Alpha: Min/Max (8-Werte-Modus) -> Indizes -> Least-Squares-Nachoptimierung (2x).
Das jeweils beste Ergebnis pro Block wird behalten. Ausgabe: rohe Blockdaten (ohne DDS-Kopf).
"""
import numpy as np


def _blocks(img):
    a = np.asarray(img, dtype=np.float32)
    h, w = a.shape[:2]
    assert h % 4 == 0 and w % 4 == 0
    b = a.reshape(h // 4, 4, w // 4, 4, 4).transpose(0, 2, 1, 3, 4).reshape(-1, 16, 4)
    return b, h, w


# ---------------- Alpha ----------------
_AT = np.array([0, 1, 1 / 7, 2 / 7, 3 / 7, 4 / 7, 5 / 7, 6 / 7], np.float32)  # Gewicht auf a1 je Index


def _alpha_pal(a0, a1):
    return a0[:, None] * (1 - _AT[None]) + a1[:, None] * _AT[None]


def _alpha_fit(al, a0, a1):
    pal = _alpha_pal(a0, a1)
    d = np.abs(al[:, :, None] - pal[:, None, :])
    idx = d.argmin(2)
    err = (d.min(2) ** 2).sum(1)
    return idx, err


def encode_alpha(al):
    a0 = al.max(1).round()
    a1 = al.min(1).round()
    idx, err = _alpha_fit(al, a0, a1)
    best = (a0.copy(), a1.copy(), idx, err)
    for _ in range(2):
        t = _AT[best[2]]
        # Least squares: al = a0*(1-t) + a1*t
        s00 = ((1 - t) ** 2).sum(1); s01 = ((1 - t) * t).sum(1); s11 = (t ** 2).sum(1)
        r0 = ((1 - t) * al).sum(1); r1 = (t * al).sum(1)
        det = s00 * s11 - s01 ** 2
        ok = np.abs(det) > 1e-6
        n0 = np.where(ok, (r0 * s11 - r1 * s01) / np.where(ok, det, 1), best[0])
        n1 = np.where(ok, (r1 * s00 - r0 * s01) / np.where(ok, det, 1), best[1])
        n0 = np.clip(n0.round(), 0, 255); n1 = np.clip(n1.round(), 0, 255)
        # exakt 0 / 255 erhalten, wenn der Block solche Pixel hat (sonst werden durchsichtige Pixel sichtbar)
        n1 = np.where(al.min(1) == 0, 0, n1)
        n0 = np.where(al.max(1) == 255, 255, n0)
        bad = n0 <= n1
        n0 = np.where(bad, best[0], n0); n1 = np.where(bad, best[1], n1)
        idx, err = _alpha_fit(al, n0, n1)
        better = err < best[3]
        best = (np.where(better, n0, best[0]), np.where(better, n1, best[1]),
                np.where(better[:, None], idx, best[2]), np.where(better, err, best[3]))
    a0, a1, idx, _ = best
    # a0 > a1 erzwingen (8-Werte-Modus); bei Gleichheit alle Indizes 0
    # Gleichheit (Block einfarbig in Alpha): Wert v > 0 -> a0=v, a1=v-1, Index 0 (= a0 = v)
    #                                        Wert 0   -> a0=1, a1=0,   Index 1 (= a1 = 0, voll durchsichtig!)
    eq = a0 <= a1
    zero = eq & (a0 == 0)
    idx = np.where(eq[:, None], np.where(zero[:, None], 1, 0), idx)
    a1 = np.where(eq, np.where(zero, 0, a0 - 1), a1)
    a0 = np.where(zero, 1, a0)
    return a0.astype(np.uint8), a1.astype(np.uint8), idx


# ---------------- Farbe ----------------
_CT = np.array([0, 1, 1 / 3, 2 / 3], np.float32)  # Gewicht auf c1 je Index (4-Farben-Modus)


def _q565(c):
    r = np.clip((c[:, 0] * 31 / 255).round(), 0, 31)
    g = np.clip((c[:, 1] * 63 / 255).round(), 0, 63)
    b = np.clip((c[:, 2] * 31 / 255).round(), 0, 31)
    code = (r.astype(np.uint32) << 11) | (g.astype(np.uint32) << 5) | b.astype(np.uint32)
    deq = np.stack([(r * 8 + r // 4), (g * 4 + g // 16), (b * 8 + b // 4)], 1).astype(np.float32)
    return code, deq


def _color_fit(px, w, c0, c1):
    pal = c0[:, None, :] * (1 - _CT[None, :, None]) + c1[:, None, :] * _CT[None, :, None]  # (n,4,3)
    d = ((px[:, :, None, :] - pal[:, None, :, :]) ** 2).sum(3)  # (n,16,4)
    idx = d.argmin(2)
    err = (d.min(2) * w).sum(1)
    return idx, err


def encode_color(px, w):
    sw = w.sum(1, keepdims=True) + 1e-6
    mean = (px * w[:, :, None]).sum(1) / sw
    x = (px - mean[:, None, :]) * np.sqrt(w)[:, :, None]
    cov = np.einsum("nki,nkj->nij", x, x)
    axis = np.ones((len(px), 3), np.float32)
    for _ in range(8):  # Potenzmethode
        axis = np.einsum("nij,nj->ni", cov, axis)
        axis /= np.linalg.norm(axis, axis=1, keepdims=True) + 1e-9
    t = ((px - mean[:, None, :]) * axis[:, None, :]).sum(2)
    tw = np.where(w > 0.02, t, np.nan)
    tmin = np.nan_to_num(np.nanmin(tw, 1)); tmax = np.nan_to_num(np.nanmax(tw, 1))
    c0 = np.clip(mean + tmax[:, None] * axis, 0, 255)
    c1 = np.clip(mean + tmin[:, None] * axis, 0, 255)
    k0, d0 = _q565(c0); k1, d1 = _q565(c1)
    idx, err = _color_fit(px, w, d0, d1)
    best = [k0, k1, d0, d1, idx, err]
    for _ in range(2):
        tt = _CT[best[4]]
        a = 1 - tt
        s00 = (w * a * a).sum(1); s01 = (w * a * tt).sum(1); s11 = (w * tt * tt).sum(1)
        r0 = (w[:, :, None] * a[:, :, None] * px).sum(1); r1 = (w[:, :, None] * tt[:, :, None] * px).sum(1)
        det = s00 * s11 - s01 ** 2
        ok = (np.abs(det) > 1e-6)[:, None]
        dd = np.where(ok[:, 0], det, 1)[:, None]
        n0 = np.where(ok, (r0 * s11[:, None] - r1 * s01[:, None]) / dd, best[2])
        n1 = np.where(ok, (r1 * s00[:, None] - r0 * s01[:, None]) / dd, best[3])
        n0 = np.clip(n0, 0, 255); n1 = np.clip(n1, 0, 255)
        k0, d0 = _q565(n0); k1, d1 = _q565(n1)
        idx, err = _color_fit(px, w, d0, d1)
        bt = err < best[5]
        best = [np.where(bt, k0, best[0]), np.where(bt, k1, best[1]), np.where(bt[:, None], d0, best[2]),
                np.where(bt[:, None], d1, best[3]), np.where(bt[:, None], idx, best[4]), np.where(bt, err, best[5])]
    k0, k1, _, _, idx, _ = best
    # c0 > c1 erzwingen (Indizes 0<->1, 2<->3 tauschen); bei Gleichheit alle Indizes 0
    swap = k0 < k1
    k0, k1 = np.where(swap, k1, k0), np.where(swap, k0, k1)
    idx = np.where(swap[:, None], np.array([1, 0, 3, 2])[idx], idx)
    idx = np.where((k0 == k1)[:, None], 0, idx)
    return k0.astype(np.uint16), k1.astype(np.uint16), idx


def compress(img):
    """PIL-RGBA-Bild -> rohe BC3-Blockdaten (bytes), Blockreihenfolge zeilenweise."""
    b, h, w = _blocks(img.convert("RGBA"))
    al = b[:, :, 3]
    a0, a1, aidx = encode_alpha(al)
    wgt = al / 255.0 + 0.03
    k0, k1, cidx = encode_color(b[:, :, :3], wgt)
    n = len(b)
    out = np.zeros((n, 16), np.uint8)
    out[:, 0] = a0
    out[:, 1] = a1
    abits = np.zeros(n, np.uint64)
    for i in range(16):
        abits |= aidx[:, i].astype(np.uint64) << np.uint64(3 * i)
    for i in range(6):
        out[:, 2 + i] = ((abits >> np.uint64(8 * i)) & np.uint64(0xFF)).astype(np.uint8)
    out[:, 8] = k0 & 0xFF; out[:, 9] = k0 >> 8
    out[:, 10] = k1 & 0xFF; out[:, 11] = k1 >> 8
    cbits = np.zeros(n, np.uint32)
    for i in range(16):
        cbits |= cidx[:, i].astype(np.uint32) << np.uint32(2 * i)
    for i in range(4):
        out[:, 12 + i] = (cbits >> np.uint32(8 * i)) & 0xFF
    return out.tobytes()
