"""Hoofd en nek als signed distance field (numpy), omgezet naar een mesh met surface nets.

Verbeterde versie van het idee uit deel 1 (Game/human.c): vloeiend samengevoegde vormen voor schedel,
kaak, kin, jukbeenderen, wenkbrauwboog, oogkassen, oogleden, neus (rug, punt, vleugels, neusgaten),
lippen met mondspleet, oren met oorholte en de nek.
Assen zoals in Blender: x opzij, y = achter (voorkant = -y), z omhoog. Eenheid: meter.
"""
import numpy as np


# ------------------------------------------------------------------ SDF-bouwstenen (gevectoriseerd)
def sph(P, c, r):
    return np.linalg.norm(P - np.asarray(c, np.float32), axis=-1) - r


def ell(P, c, r):
    q = (P - np.asarray(c, np.float32)) / np.asarray(r, np.float32)
    q2 = q / np.asarray(r, np.float32)
    k0 = np.linalg.norm(q, axis=-1)
    k1 = np.maximum(np.linalg.norm(q2, axis=-1), 1e-9)
    return k0 * (k0 - 1.0) / k1


def cap(P, a, b, ra, rb=None):
    rb = ra if rb is None else rb
    a = np.asarray(a, np.float32)
    b = np.asarray(b, np.float32)
    ba = b - a
    pa = P - a
    t = np.clip((pa @ ba) / max(float(ba @ ba), 1e-12), 0.0, 1.0)
    return np.linalg.norm(pa - t[..., None] * ba, axis=-1) - (ra + (rb - ra) * t)


def smin(a, b, k):
    h = np.clip(0.5 + 0.5 * (b - a) / k, 0.0, 1.0)
    return b + (a - b) * h - k * h * (1.0 - h)


def smax(a, b, k):
    return -smin(-a, -b, k)


def head_sdf(P, c, f, fat):
    """P: (..., 3) punten. c: hoofdmidden (tussen de oren, op ooghoogte). f: vrouw. fat: 0.88..1.22."""
    c = np.asarray(c, np.float32)
    s = 0.95 if f else 1.0          # vrouwen iets kleiner hoofd
    g = 1.0 + 0.6 * (fat - 1.0)     # dikker = vollere wangen en kaak

    def C(x, y, z):
        return c + np.array([x, y, z], np.float32) * s

    d = ell(P, C(0, 0.012, 0.025), np.array([0.076, 0.097, 0.092]) * s)                       # schedel
    d = smin(d, ell(P, C(0, -0.03, -0.04), np.array([0.064 * g, 0.074, 0.083]) * s), 0.03)     # gezicht/kaak
    for sx in (-1, 1):
        d = smin(d, sph(P, C(sx * (0.050 if f else 0.056) * g, 0.008, -0.075), 0.028 * s * g), 0.025)   # kaakhoek
        d = smin(d, ell(P, C(sx * 0.048, -0.062, -0.006), np.array([0.022, 0.015, 0.014]) * s), 0.02)  # jukbeen
        d = smin(d, ell(P, C(sx * 0.042, -0.06, -0.05), np.array([0.025 * g, 0.02, 0.025]) * s), 0.02)  # wang
    d = smin(d, ell(P, C(0, -0.073, -0.104), np.array([0.026, 0.019, 0.022]) * s), 0.02)      # kin
    # wenkbrauwboog
    br = 0.010 if f else 0.0125
    d = smin(d, cap(P, C(-0.046, -0.082, 0.031), C(0.046, -0.082, 0.031), br * s), 0.016)
    # oogkassen (uitgehold)
    for sx in (-1, 1):
        d = smax(d, -ell(P, C(sx * 0.032, -0.09, 0.012), np.array([0.019, 0.016, 0.0125]) * s), 0.007)
    # oogleden (boven en onder)
    for sx in (-1, 1):
        d = smin(d, ell(P, C(sx * 0.032, -0.0835, 0.0205), np.array([0.0165, 0.0095, 0.0058]) * s), 0.004)
        d = smin(d, ell(P, C(sx * 0.032, -0.0848, 0.0025), np.array([0.0155, 0.0072, 0.004]) * s), 0.004)
    # neus
    nsz = 0.86 if f else 1.0
    d = smin(d, cap(P, C(0, -0.088, 0.022), C(0, -0.108 * nsz - 0.0, -0.024), 0.0085 * s, 0.0115 * s), 0.01)
    d = smin(d, sph(P, C(0, -0.111 + (1 - nsz) * 0.02, -0.03), 0.0128 * s * nsz), 0.008)
    for sx in (-1, 1):
        d = smin(d, sph(P, C(sx * 0.0145, -0.099, -0.034), 0.0092 * s * nsz), 0.006)            # neusvleugels
        d = smax(d, -sph(P, C(sx * 0.0078, -0.104, -0.0415), 0.0046 * s), 0.002)                # neusgaten
    # lippen
    lp = 1.15 if f else 1.0
    d = smin(d, ell(P, C(0, -0.094, -0.0545), np.array([0.0245, 0.011 * lp, 0.0078 * lp]) * s), 0.006)
    d = smin(d, ell(P, C(0, -0.0915, -0.068), np.array([0.0215, 0.0115 * lp, 0.0085 * lp]) * s), 0.006)
    d = smax(d, -ell(P, C(0, -0.101, -0.0615), np.array([0.0245, 0.012, 0.0017]) * s), 0.0018)  # mondspleet
    for sx in (-1, 1):
        d = smax(d, -sph(P, C(sx * 0.0255, -0.088, -0.062), 0.0028 * s), 0.003)                 # mondhoeken
    # oren
    for sx in (-1, 1):
        d = smin(d, ell(P, C(sx * 0.079, 0.008, 0.0), np.array([0.0085, 0.0205, 0.031]) * s), 0.006)
        d = smax(d, -ell(P, C(sx * 0.0855, 0.006, -0.001), np.array([0.0042, 0.0125, 0.02]) * s), 0.0025)
        d = smax(d, -sph(P, C(sx * 0.079, 0.0, -0.004), 0.0045 * s), 0.002)                    # gehoorgang
    # nek (loopt naar beneden het lichaam in)
    d = smin(d, cap(P, C(0, 0.012, -0.075), C(0, 0.018, -0.21), 0.05 * s * (0.9 + 0.1 * fat), 0.046 * s), 0.03)
    return d


EYE_OFFSETS = [(-0.032, -0.0775, 0.012), (0.032, -0.0775, 0.012)]   # oogbollen (x s), straal 0.0118 x s


# ------------------------------------------------------------------ surface nets
def surface_nets(F, origin, h):
    """F: (nx, ny, nz) SDF-waarden op een rooster. Geeft (vertices (N,3), quads (M,4))."""
    nx, ny, nz = F.shape
    inside = F < 0
    # cellen met een tekenwissel
    c000 = inside[:-1, :-1, :-1]
    corners = [inside[i:nx - 1 + i, j:ny - 1 + j, k:nz - 1 + k] for i in (0, 1) for j in (0, 1) for k in (0, 1)]
    anyin = np.zeros_like(c000)
    allin = np.ones_like(c000)
    for cc in corners:
        anyin |= cc
        allin &= cc
    active = anyin & ~allin
    idx = np.full(active.shape, -1, np.int64)
    ci = np.nonzero(active)
    nv = len(ci[0])
    idx[ci] = np.arange(nv)
    # vertex = gemiddelde van de randkruisingen
    acc = np.zeros((nv, 3), np.float64)
    cnt = np.zeros(nv, np.float64)
    I, J, K = ci
    edges = []
    for a in ((0, 0, 0), (0, 1, 0), (0, 0, 1), (0, 1, 1)):
        edges.append((a, (a[0] + 1, a[1], a[2])))
    for a in ((0, 0, 0), (1, 0, 0), (0, 0, 1), (1, 0, 1)):
        edges.append((a, (a[0], a[1] + 1, a[2])))
    for a in ((0, 0, 0), (1, 0, 0), (0, 1, 0), (1, 1, 0)):
        edges.append((a, (a[0], a[1], a[2] + 1)))
    for a, b in edges:
        fa = F[I + a[0], J + a[1], K + a[2]]
        fb = F[I + b[0], J + b[1], K + b[2]]
        m = (fa < 0) != (fb < 0)
        t = np.where(m, fa / np.where(m, fa - fb, 1.0), 0.0)
        pa = np.stack([I + a[0], J + a[1], K + a[2]], -1).astype(np.float64)
        pb = np.stack([I + b[0], J + b[1], K + b[2]], -1).astype(np.float64)
        p = pa + (pb - pa) * t[:, None]
        acc += p * m[:, None]
        cnt += m
    verts = acc / np.maximum(cnt, 1)[:, None] * h + np.asarray(origin, np.float64)
    # vlakken: elke roosterrand met tekenwissel -> quad van de 4 cellen eromheen
    quads = []
    # x-randen: (i,j,k)-(i+1,j,k), cellen (i, j-1..j, k-1..k)
    e = inside[:-1, 1:-1, 1:-1] != inside[1:, 1:-1, 1:-1]
    i, j, k = np.nonzero(e)
    j += 1
    k += 1
    flip = inside[i, j, k]
    q = np.stack([idx[i, j - 1, k - 1], idx[i, j, k - 1], idx[i, j, k], idx[i, j - 1, k]], -1)
    q[flip] = q[flip][:, ::-1]
    quads.append(q)
    e = inside[1:-1, :-1, 1:-1] != inside[1:-1, 1:, 1:-1]
    i, j, k = np.nonzero(e)
    i += 1
    k += 1
    flip = inside[i, j, k]
    q = np.stack([idx[i - 1, j, k - 1], idx[i - 1, j, k], idx[i, j, k], idx[i, j, k - 1]], -1)
    q[flip] = q[flip][:, ::-1]
    quads.append(q)
    e = inside[1:-1, 1:-1, :-1] != inside[1:-1, 1:-1, 1:]
    i, j, k = np.nonzero(e)
    i += 1
    j += 1
    flip = inside[i, j, k]
    q = np.stack([idx[i - 1, j - 1, k], idx[i, j - 1, k], idx[i, j, k], idx[i - 1, j, k]], -1)
    q[flip] = q[flip][:, ::-1]
    quads.append(q)
    quads = np.concatenate(quads, 0)
    quads = quads[(quads >= 0).all(1)]
    return verts.astype(np.float32), quads


def build_head(c, f, fat, h=0.002):
    c = np.asarray(c, np.float32)
    lo = c + np.array([-0.115, -0.14, -0.235], np.float32)
    hi = c + np.array([0.115, 0.125, 0.135], np.float32)
    n = np.ceil((hi - lo) / h).astype(int) + 1
    xs = lo[0] + np.arange(n[0], dtype=np.float32) * h
    ys = lo[1] + np.arange(n[1], dtype=np.float32) * h
    zs = lo[2] + np.arange(n[2], dtype=np.float32) * h
    F = np.empty((n[0], n[1], n[2]), np.float32)
    # per x-plak, om geheugen te sparen
    Y, Z = np.meshgrid(ys, zs, indexing="ij")
    for a in range(n[0]):
        P = np.stack([np.full_like(Y, xs[a]), Y, Z], -1)
        F[a] = head_sdf(P, c, f, fat)
    # rand van het rooster: buiten (onderkant van de nek blijft open -> dicht maken)
    F[:, :, 0] = np.maximum(F[:, :, 0], 0.001)
    verts, quads = surface_nets(F, lo, h)
    return verts, quads
